// Compiled twice by tools/package_windows.py. Setup contains the portable ZIP.
// The smaller copy beside the engine handles first run and starts the game.
using System;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Text;
using System.Windows.Forms;

[assembly: AssemblyTitle("OpenHellbender")]
[assembly: AssemblyCompany("OpenHellbender contributors")]
[assembly: AssemblyProduct("OpenHellbender")]

namespace OpenHellbender {
    internal sealed class Options {
        internal string Target = Install.IsSetup
            ? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Programs", "OpenHellbender")
            : Player.Here;
        internal string Source = "", Disc = "";
        internal bool Movies = true, Quiet;

        internal Options(string[] args) {
            for (int i = 0; i < args.Length; i++) {
                string flag = args[i];
                if (flag == "--setup") continue;
                if (flag == "--quiet") { Quiet = true; continue; }
                if (flag == "--no-movies") { Movies = false; continue; }
                if (++i == args.Length || args[i].StartsWith("--") || String.IsNullOrWhiteSpace(args[i]))
                    throw new ArgumentException("Expected a folder after " + flag);
                string dir = Path.GetFullPath(args[i]);
                if (flag == "--install-dir" && Install.IsSetup) Target = dir;
                else if (flag == "--game-dir") Source = dir;
                else if (flag == "--disc-dir") Disc = dir;
                else throw new ArgumentException("Unknown option " + flag);
            }
        }

        internal Media Detect() {
            if (Source.Length != 0) return Media.Read(Source, Disc);
            if (Disc.Length != 0) return Media.Read(Path.Combine(Target, "game"), Disc);
            // An unattended upgrade can only reuse its own game folder.
            if (Quiet) return Media.Read(Path.Combine(Target, "game"), "");
            return Media.Find(Media.Locations(Target, Player.Here));
        }
    }

    internal static class Player {
        internal static readonly string Here = AppDomain.CurrentDomain.BaseDirectory;

        // Quote a Windows argv element, including quotes and trailing backslashes.
        static string Quote(string arg) {
            var line = new StringBuilder("\"");
            int slashes = 0;
            foreach (char c in arg) {
                if (c == '\\') { slashes++; continue; }
                if (c == '"') slashes = 2 * slashes + 1;
                line.Append('\\', slashes).Append(c);
                slashes = 0;
            }
            return line.Append('\\', 2 * slashes).Append('"').ToString();
        }

        static ProcessStartInfo StartInfo(string dir, params string[] args) {
            string file = Path.Combine(dir, Install.Engine);
            if (!File.Exists(file)) throw new IOException("Extract the whole OpenHellbender package or run setup again.\nMissing " + file);
            return new ProcessStartInfo(file, String.Join(" ", Array.ConvertAll(args, Quote))) {
                WorkingDirectory = dir, UseShellExecute = false, CreateNoWindow = true
            };
        }

        // Null means success. The engine checks the archive directories without opening a window.
        internal static string Check(string dir, string game) {
            var start = game == null ? StartInfo(dir, "--check-game") : StartInfo(dir, "--check-game", "--game", game);
            start.RedirectStandardError = true;
            start.RedirectStandardOutput = true;
            using (var child = Process.Start(start)) {
                var error = child.StandardError.ReadToEndAsync();
                var report = child.StandardOutput.ReadToEndAsync();
                if (!child.WaitForExit(60000)) {
                    child.Kill();
                    child.WaitForExit();
                    return "The game files took too long to read.";
                }
                if (child.ExitCode == 0 && report.Result.Contains("23/23 campaign levels")) return null;
                return error.Result.Trim().Length != 0 ? error.Result.Trim() : "Check the game files and try again.";
            }
        }

        internal static int Play(string dir, string[] args) {
            var start = StartInfo(dir, args);
            if (args.Length == 0) {
                using (Process game = Process.Start(start)) return 0;
            }
            // Scripts can use the launcher too, with the same arguments, output and exit status.
            start.WorkingDirectory = Directory.GetCurrentDirectory();
            start.RedirectStandardOutput = start.RedirectStandardError = true;
            using (var child = Process.Start(start)) {
                var output = child.StandardOutput.BaseStream.CopyToAsync(Console.OpenStandardOutput());
                var errors = child.StandardError.BaseStream.CopyToAsync(Console.OpenStandardError());
                child.WaitForExit();
                output.Wait();
                errors.Wait();
                return child.ExitCode;
            }
        }

        internal static void Shortcut(string where, string dir) {
            if (String.IsNullOrEmpty(where)) throw new IOException("Windows could not locate the shortcuts folder.");
            string path = Path.Combine(where, "OpenHellbender.lnk");
            dynamic shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell", true));
            dynamic link = shell.CreateShortcut(path);
            string play = Path.Combine(dir, Install.Launcher);
            if (File.Exists(path) && !String.Equals(link.TargetPath, play, StringComparison.OrdinalIgnoreCase))
                throw new IOException("A different shortcut already exists.\n" + path);
            link.TargetPath = play;
            link.Arguments = "";
            link.WorkingDirectory = dir;
            link.Description = "Play OpenHellbender";
            link.IconLocation = play + ",0";
            link.Save();
        }

        [STAThread]
        static int Main(string[] args) {
            bool launch = !Install.IsSetup && (args.Length == 0 || args[0] != "--setup");
            bool quiet = Array.IndexOf(args, "--quiet") >= 0 || (launch && args.Length != 0);
            try {
                if (quiet) {
                    Console.SetOut(new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false)) { AutoFlush = true });
                    Console.SetError(new StreamWriter(Console.OpenStandardError(), new UTF8Encoding(false)) { AutoFlush = true });
                }
                if (launch && (args.Length != 0 || Check(Here, null) == null)) return Play(Here, args);
                var options = new Options(args);
                if (options.Quiet) {
                    Media data = options.Detect();
                    if (!options.Movies) data.Films.Clear();
                    new Install(options.Target, Console.WriteLine).Run(data);
                    Console.WriteLine("Ready: " + Path.Combine(options.Target, Install.Launcher));
                    return 0;
                }
                Application.EnableVisualStyles();
                Application.SetCompatibleTextRenderingDefault(false);
                using (var form = new SetupForm(options))
                    return form.ShowDialog() == DialogResult.OK ? 0 : 1;
            } catch (Exception error) {
                if (quiet) Console.Error.WriteLine(error.Message);
                else MessageBox.Show(error.Message, "OpenHellbender", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return 1;
            }
        }
    }
}
