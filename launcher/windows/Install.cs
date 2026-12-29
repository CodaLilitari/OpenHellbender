// Copy only the package and the player's data files. A package upgrade never owns
// saves, preferences, texture packs, or any other file in the destination.
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;

namespace OpenHellbender {
    internal sealed class Install {
        internal const string Receipt = "OpenHellbender.files";
        const string SystemDir = @"game\system\";
        internal const string Engine = "openhellbender.exe";
        internal const string Launcher = "Play OpenHellbender.exe";
        internal static readonly bool IsSetup =
            Assembly.GetExecutingAssembly().GetManifestResourceInfo("package.zip") != null;

        readonly string target, stage;
        readonly Action<string> status;
        readonly List<string> pending = new List<string>();
        readonly Dictionary<string, string> owned = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        bool keep;

        internal Install(string path, Action<string> progress) {
            if (String.IsNullOrWhiteSpace(path)) throw new IOException("Choose an installation folder.");
            target = Path.GetFullPath(path);
            if (target == Path.GetPathRoot(target)) throw new IOException("Choose a folder inside the drive.");
            target = target.TrimEnd('\\', '/');
            stage = Path.Combine(target, ".ohb-" + Guid.NewGuid().ToString("N").Substring(0, 12));
            status = progress;
        }

        static string Digest(Stream bytes) {
            using (var hash = SHA256.Create())
                return BitConverter.ToString(hash.ComputeHash(bytes)).Replace("-", "").ToLowerInvariant();
        }

        static string Digest(string file) {
            using (var bytes = File.OpenRead(file)) return Digest(bytes);
        }

        // Do not follow a player's old game junction back into their original installation.
        string Destination(string relative) {
            string dest = Path.GetFullPath(Path.Combine(target, relative));
            if (!dest.StartsWith(target + @"\", StringComparison.OrdinalIgnoreCase))
                throw new IOException("Invalid setup path.");
            for (string part = dest; part != null; part = Path.GetDirectoryName(part)) {
                if ((File.Exists(part) || Directory.Exists(part)) &&
                    (File.GetAttributes(part) & FileAttributes.ReparsePoint) != 0)
                    throw new IOException("Choose a folder without links or junctions.\n" + part);
            }
            return dest;
        }

        void ReadReceipt() {
            string path = Destination(Receipt);
            if (!File.Exists(path)) {
                if (!IsSetup) throw new IOException("Missing " + Receipt + ". Extract the whole portable ZIP to an empty folder.");
                if (Directory.Exists(target) && Directory.EnumerateFileSystemEntries(target).Any())
                    throw new IOException("Choose an empty folder or a previous OpenHellbender package. " +
                        "Your original game goes in the game files box.");
                return;
            }
            foreach (string line in File.ReadLines(path))
                if (line.Length > 66 && line.Substring(64, 2) == "  ")
                    owned[line.Substring(66).Replace('/', '\\')] = line.Substring(0, 64);
            if (!owned.ContainsKey(Engine) || !owned.ContainsKey(Launcher))
                throw new IOException("The OpenHellbender file list is incomplete. Choose an empty installation folder.");
            owned[Receipt] = Digest(path);
        }

        void Queue(string relative) {
            string dest = Destination(relative);
            if (Directory.Exists(dest)) throw new IOException("A folder is in the way.\n" + dest);
            if (File.Exists(dest)) {
                string actual = Digest(dest), expected;
                if (Digest(Path.Combine(stage, relative)) == actual) return;
                if (!owned.TryGetValue(relative, out expected) || relative.StartsWith(@"game\", StringComparison.OrdinalIgnoreCase)
                    || expected != actual)
                    throw new IOException("An existing file differs. To keep it, choose a new installation folder.\n" + dest);
            }
            pending.Add(relative);
        }

        void Unpack() {
            status("Checking the standalone package…");
            var self = Assembly.GetExecutingAssembly();
            using (Stream zip = self.GetManifestResourceStream("package.zip"))
            using (var expected = new StreamReader(self.GetManifestResourceStream("package.sha256"))) {
                if (Digest(zip) != expected.ReadToEnd().Trim()) throw new IOException("Damaged installer. Get a fresh copy.");
                zip.Position = 0;
                using (var files = new ZipArchive(zip, ZipArchiveMode.Read)) {
                    foreach (var entry in files.Entries) {
                        string name = entry.FullName.Replace('/', '\\');
                        if (Path.IsPathRooted(name) || name.Contains("..") || name.Contains(":"))
                            throw new IOException("Invalid package entry.");
                        string path = Path.Combine(stage, name);
                        Directory.CreateDirectory(Path.GetDirectoryName(path));
                        using (Stream input = entry.Open())
                        using (Stream output = new FileStream(path, FileMode.CreateNew)) input.CopyTo(output);
                        Queue(name);
                    }
                }
            }
        }

        void Copy(string source, string relative) {
            string path = Path.Combine(stage, relative);
            Directory.CreateDirectory(Path.GetDirectoryName(path));
            using (Stream input = File.OpenRead(source))
            using (Stream output = new FileStream(path, FileMode.CreateNew))
                input.CopyTo(output);
            Queue(relative);
        }

        // A damaged disc may still have the four-byte signature. Match the
        // standalone reader's limits and make sure the last frame is present.
        static bool CompleteMovie(BinaryReader input) {
            long length = input.BaseStream.Length;
            if (length < 104 || input.ReadUInt32() != 0x324b4d53) return false; // SMK2
            uint width = input.ReadUInt32(), height = input.ReadUInt32(), frames = input.ReadUInt32();
            if (width == 0 || width > 1024 || width % 4 != 0 || height == 0 || height > 4096 ||
                frames == 0 || frames > 1000000) return false;
            input.BaseStream.Position = 20;
            frames += input.ReadUInt32() & 1;  // optional loop frame
            input.BaseStream.Position = 52;
            uint trees = input.ReadUInt32();
            long needed = 104 + 5L * frames + trees;
            if (trees > (1 << 25) || needed > length) return false;
            input.BaseStream.Position = 104;
            for (int i = 0; i < frames; i++) {
                uint size = input.ReadUInt32() & ~3u;
                needed += size;
                if (size > (1 << 26) || needed > length) return false;
            }
            return true;
        }

        void StageData(Media data) {
            status("Checking the two game archives…");
            Copy(data.Game, SystemDir + "GAME.POD");
            Copy(data.Startup, SystemDir + "STARTUP.POD");
            string check = Player.Check(IsSetup ? stage : target, Path.Combine(stage, "game"));
            if (check != null) throw new IOException("Could not verify the game files.\n" + check);
            // Flights that the original has saved. One that is here already stays as it is.
            foreach (string save in data.Saves) {
                string relative = @"game\data\" + Path.GetFileName(save);
                if (!File.Exists(Destination(relative))) Copy(save, relative);
            }
            int i = 0;
            foreach (string film in data.Films) {
                string name = SystemDir + @"Story\" + Path.GetFileName(film);
                status("Copying movies  ·  " + (++i) + " / " + data.Films.Count);
                if (String.Equals(Path.GetFullPath(film), Destination(name), StringComparison.OrdinalIgnoreCase))
                    continue;
                using (var input = new BinaryReader(File.OpenRead(film))) {
                    if (!CompleteMovie(input))
                        throw new IOException("This movie is unreadable. Clear Include movies to skip the films.\n" + film);
                }
                Copy(film, name);
            }
        }

        // Stage everything first. A file that's in use can still fail during the switch.
        // Keep each original until the last rename succeeds, and undo in reverse order.
        void Commit() {
            int done = 0;
            try {
                foreach (string relative in pending) {
                    string dest = Destination(relative);
                    string file = Path.Combine(stage, relative);
                    Directory.CreateDirectory(Path.GetDirectoryName(dest));
                    if (File.Exists(dest)) {
                        string expected;
                        if (!owned.TryGetValue(relative, out expected) || Digest(dest) != expected)
                            throw new IOException("A file changed during setup.\n" + dest);
                        File.Replace(file, dest, Path.Combine(stage, "old-" + done));
                    } else File.Move(file, dest);
                    done++;
                }
            } catch {
                while (done > 0) {
                    string relative = pending[--done];
                    string backup = Path.Combine(stage, "old-" + done);
                    try {
                        string dest = Destination(relative);
                        if (File.Exists(backup)) File.Replace(backup, dest, null);
                        else File.Move(dest, Path.Combine(stage, relative));
                    } catch { keep = true; }
                }
                if (keep) throw new IOException("Close the game. Setup could not restore every file. Backups are in\n" + stage);
                throw;
            }
        }

        internal void Run(Media data) {
            if (!data.Ready) throw new IOException(data.Describe());
            ReadReceipt();
            Directory.CreateDirectory(target);
            using (var guard = new FileStream(Destination(".ohb-setup.lock"), FileMode.CreateNew,
                    FileAccess.Write, FileShare.None, 1, FileOptions.DeleteOnClose)) {
                Directory.CreateDirectory(stage);
                try {
                    if (IsSetup) Unpack();
                    StageData(data);
                    status("Finishing setup…");
                    Commit();
                } finally {
                    if (!keep) Directory.Delete(stage, true);
                }
            }
        }
    }
}
