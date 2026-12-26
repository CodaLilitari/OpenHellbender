// The retail installer can leave GAME.POD and the films on the disc.
// Probe just the known locations. Never run the CD's setup or write to the source.
using System;
using System.Collections.Generic;
using System.IO;

namespace OpenHellbender {
    internal sealed class Media {
        internal string Source = "", Disc = "";
        internal string Game, Startup;
        internal long ArchiveBytes, FilmBytes;
        internal readonly List<string> Films = new List<string>();
        internal bool Ready { get { return Game != null && Startup != null; } }

        // Keep unrelated files out of game/system/Story, even if they have an SMK extension.
        static readonly string[] Movies = (
            "ASTRIN ASTROID1 ASTROUT CHIMBRF CHIMERA1 CREDITS EJECT ENDING EYRBRF EYRDIE " +
            "EYRIE1 HELL INTRO IOWAH1 IOWAHDIE IOWBRF KRESH1 KRESHBRF KRESHDIE MORBBRF " +
            "MORBIN MORBOS1 MSLOGO SHIV1IN SHIV1OUT SHIV2DIE SHIV2OUT SNOWBRF SNOWIN " +
            "SNOWOUT TRI YOUDIE").Split(' ');

        static IEnumerable<string> Folders(string root) {
            if (String.IsNullOrEmpty(root) || !Directory.Exists(root)) yield break;
            foreach (string name in new[] { "", "HELLBEND", "Hellbender", "game" }) {
                string dir = Path.Combine(root, name);
                if (!Directory.Exists(dir)) continue;
                yield return dir;
                yield return Path.Combine(dir, "system");
                yield return Path.Combine(dir, "data");
            }
        }

        void Look(string path, HashSet<string> seen) {
            foreach (string dir in Folders(path)) {
                if (!Directory.Exists(dir)) continue;
                if (Game == null && File.Exists(Path.Combine(dir, "GAME.POD")))
                    Game = Path.Combine(dir, "GAME.POD");
                if (Startup == null && File.Exists(Path.Combine(dir, "STARTUP.POD")))
                    Startup = Path.Combine(dir, "STARTUP.POD");
                string story = Path.Combine(dir, "Story");
                if (!Directory.Exists(story)) continue;
                foreach (string name in Movies) {
                    string film = Path.Combine(story, name + ".SMK");
                    if (File.Exists(film) && seen.Add(name)) Films.Add(film);
                }
            }
        }

        internal static Media Read(string source, string disc) {
            var media = new Media { Source = source ?? "", Disc = disc ?? "" };
            var seen = new HashSet<string>();
            media.Look(media.Source, seen);
            media.Look(media.Disc, seen);
            if (media.Ready) {
                media.ArchiveBytes = new FileInfo(media.Game).Length + new FileInfo(media.Startup).Length;
                foreach (string movie in media.Films) media.FilmBytes += new FileInfo(movie).Length;
            }
            return media;
        }

        internal string Describe() {
            if (Ready) return "Both archives found. " +
                (Films.Count == 0 ? "Movies are optional." : Films.Count + (Films.Count == 1 ? " movie available." : " movies available."));
            if (Startup != null) return "Add the disc folder below for GAME.POD.";
            if (Game != null) return "Add a folder containing STARTUP.POD.";
            return "Choose a folder with GAME.POD and STARTUP.POD.";
        }

        internal static IEnumerable<string> Locations(string target, string beside) {
            yield return Path.Combine(target, "game");
            yield return beside;
            foreach (var key in new[] { Environment.SpecialFolder.ProgramFilesX86, Environment.SpecialFolder.ProgramFiles }) {
                string location = Environment.GetFolderPath(key);
                if (location.Length > 0) yield return Path.Combine(location, "Microsoft Games", "Hellbender");
            }
            foreach (DriveInfo drive in DriveInfo.GetDrives()) {
                if (drive.DriveType != DriveType.CDRom && drive.DriveType != DriveType.Fixed &&
                    drive.DriveType != DriveType.Removable) continue;
                if (!drive.IsReady) continue;
                string root = drive.RootDirectory.FullName;
                // Show an actual install folder in preference to the entire drive.
                yield return Path.Combine(root, "HELLBEND");
                yield return Path.Combine(root, "Hellbender");
                yield return Path.Combine(root, "Games", "Hellbender");
                yield return root;
            }
        }

        internal static Media Find(IEnumerable<string> places) {
            // Prefer a complete copy to combining two partial ones from different drives.
            Media small = null, disc = null;
            foreach (string path in places) {
                Media next;
                try { next = Read(path, ""); }
                catch (IOException) { continue; }             // e.g. an ejected CD
                catch (UnauthorizedAccessException) { continue; }
                if (next.Ready) return next;
                if (next.Startup != null && small == null) small = next;
                if (next.Game != null && disc == null) disc = next;
            }
            if (small != null && disc != null) return Read(small.Source, disc.Source);
            return small ?? disc ?? new Media();
        }
    }
}
