using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.IO;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace OpenHellbender {
    internal sealed class SetupForm : Form {
        static readonly Color Ink = Color.FromArgb(19, 39, 59);
        static readonly Color Muted = Color.FromArgb(66, 87, 109);
        static readonly Color Sea = Color.FromArgb(0, 101, 106);
        static readonly Color Paper = Color.FromArgb(248, 250, 252);

        readonly Panel fields, footer;
        readonly TextBox source, disc, folder;
        readonly Label message, progress;
        readonly CheckBox movies, startMenu, desktop;
        readonly Button primary, cancel;
        readonly LinkLabel find;
        readonly Timer timer = new Timer { Interval = 300 };
        bool busy, done, wantMovies;
        Media selected;
        int revision;

        Label LabelAt(Control parent, string text, int x, int y, int w, bool bold) {
            var label = new Label { Text = text, ForeColor = bold ? Ink : Muted,
                Bounds = new Rectangle(x, y, w, 24), TextAlign = ContentAlignment.MiddleLeft };
            label.Font = bold ? new Font(Font, FontStyle.Bold) : Font;
            parent.Controls.Add(label);
            return label;
        }

        Button ButtonAt(Control parent, string text, int x, int y, int w, EventHandler action) {
            var button = new Button { Text = text, Bounds = new Rectangle(x, y, w, 34), FlatStyle = FlatStyle.Flat,
                BackColor = Color.White, ForeColor = Ink, Cursor = Cursors.Hand };
            button.FlatAppearance.BorderColor = Color.FromArgb(183, 195, 205);
            button.Click += action;
            parent.Controls.Add(button);
            return button;
        }

        CheckBox Choice(string text, int x, int y, int w, bool selected) {
            var box = new CheckBox { Text = text, Bounds = new Rectangle(x, y, w, 26), Checked = selected };
            fields.Controls.Add(box);
            return box;
        }

        TextBox Row(string name, string value, int y, bool install) {
            LabelAt(fields, name, 28, y, 316, true);
            bool fixedPath = install && !Install.IsSetup;
            var box = new TextBox { Text = value, AccessibleName = name, ForeColor = Ink, ReadOnly = fixedPath,
                Bounds = new Rectangle(29, y + 31, fixedPath ? 561 : 452, 27) };
            fields.Controls.Add(box);
            if (!fixedPath) ButtonAt(fields, "Browse…", 492, y + 26, 100, delegate {
                using (var picker = new FolderBrowserDialog { Description = name, ShowNewFolderButton = install }) {
                    if (Directory.Exists(box.Text)) picker.SelectedPath = box.Text;
                    if (picker.ShowDialog(this) == DialogResult.OK) box.Text = picker.SelectedPath;
                }
            });
            return box;
        }

        static void Header(object sender, PaintEventArgs e) {
            var panel = (Control)sender;
            Graphics g = e.Graphics;
            g.ScaleTransform(panel.Width / 620f, panel.Height / 98f);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.ClearTypeGridFit;
            using (var shade = new LinearGradientBrush(new Point(0, 0), new Point(620, 98), Ink, Color.FromArgb(12, 70, 83)))
                g.FillRectangle(shade, 0, 0, 620, 98);
            using (var line = new Pen(Color.FromArgb(58, 139, 151), 1)) {
                for (int r = 62; r < 194; r += 23) g.DrawEllipse(line, 534 - r, 124 - r, 2 * r, 2 * r);
                line.Color = Color.FromArgb(126, 226, 211);
                g.DrawBezier(line, 385, 110, 450, 30, 567, 4, 631, 39);
            }
            using (var sun = new SolidBrush(Color.FromArgb(255, 180, 90))) g.FillEllipse(sun, 520, 20, 16, 16);
            using (var title = new Font("Segoe UI", 28, FontStyle.Bold, GraphicsUnit.Pixel))
                g.DrawString("OpenHellbender", title, Brushes.White, 24, 15);
            using (var small = new Font("Segoe UI", 15, FontStyle.Regular, GraphicsUnit.Pixel))
            using (var light = new SolidBrush(Color.FromArgb(166, 232, 225)))
                g.DrawString("Standalone engine for Windows", small, light, 26, 56);
        }

        internal SetupForm(Options initial) {
            SuspendLayout();
            AutoScaleDimensions = new SizeF(96, 96);
            AutoScaleMode = AutoScaleMode.Dpi;
            Font = new Font("Segoe UI", 10);
            Text = Install.IsSetup ? "OpenHellbender Setup" : "OpenHellbender · Game files";
            Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            ClientSize = new Size(620, 515);
            AutoScroll = true;             // keep the actions reachable on small displays at high DPI
            BackColor = Paper;
            ForeColor = Ink;
            var top = new Panel { Bounds = new Rectangle(0, 0, 620, 98) };
            top.Paint += Header;
            Controls.Add(top);
            fields = new Panel { Bounds = new Rectangle(0, 98, 620, 343) };
            Controls.Add(fields);
            string existing = Path.Combine(initial.Target, "game");
            string sourceDir = initial.Source.Length == 0 && initial.Disc.Length > 0 && Directory.Exists(existing)
                ? existing : initial.Source;
            source = Row("Hellbender game files", sourceDir, 15, false);
            find = new LinkLabel { Font = Font, Text = "Find automatically", LinkColor = Sea, ActiveLinkColor = Ink,
                Bounds = new Rectangle(403, 15, 187, 24), TextAlign = ContentAlignment.MiddleRight };
            fields.Controls.Add(find);
            find.LinkClicked += async delegate { await Detect(true); };
            message = LabelAt(fields, "Choose your existing game folder or mounted disc.", 28, 76, 565, false);
            disc = Row("Additional disc folder", initial.Disc, 111, false);
            var hint = LabelAt(fields, "Optional if some files are on the CD", 291, 111, 301, false);
            hint.TextAlign = ContentAlignment.MiddleRight;
            folder = Row(Install.IsSetup ? "Install to" : "Portable game folder", initial.Target, 191, true);
            LabelAt(fields, "Setup copies your data here and leaves your originals and saves alone.", 28, 253, 565, false);
            wantMovies = initial.Movies;
            movies = Choice("Include movies", 30, 294, 184, false);
            movies.Enabled = false;
            movies.Click += delegate { wantMovies = movies.Checked; ShowSize(); };
            startMenu = Choice("Start menu", 236, 294, 150, Install.IsSetup);
            desktop = Choice("Desktop shortcut", 421, 294, 173, false);
            footer = new Panel { Bounds = new Rectangle(0, 441, 620, 74), BackColor = Color.FromArgb(232, 239, 243) };
            Controls.Add(footer);
            progress = LabelAt(footer, "", 28, 10, 305, false);
            progress.Height = 54;
            cancel = ButtonAt(footer, "Cancel", 353, 20, 94, delegate { Close(); });
            primary = ButtonAt(footer, Install.IsSetup ? "&Install" : "&Import", 460, 20, 132, async delegate { await Next(); });
            primary.BackColor = Sea;
            primary.FlatAppearance.BorderColor = Sea;
            primary.ForeColor = Color.White;
            primary.Font = new Font(Font, FontStyle.Bold);
            primary.EnabledChanged += delegate {
                primary.BackColor = primary.FlatAppearance.BorderColor =
                    primary.Enabled ? Sea : Color.FromArgb(190, 205, 215);
            };
            primary.Enabled = false;
            AcceptButton = primary;
            CancelButton = cancel;
            source.TextChanged += Changed;
            disc.TextChanged += Changed;
            if (Install.IsSetup) folder.TextChanged += Changed;
            timer.Tick += async delegate { timer.Stop(); await Detect(false); };
            Shown += async delegate { await Detect(initial.Source == "" && initial.Disc == ""); };
            FormClosing += delegate(object sender, FormClosingEventArgs e) {
                e.Cancel = busy;
                if (done) DialogResult = DialogResult.OK;
            };
            FormClosed += delegate { timer.Dispose(); };
            ResumeLayout();
        }

        void ShowSize() {
            if (selected == null || !selected.Ready) { progress.Text = ""; return; }
            long bytes = selected.ArchiveBytes + (movies.Checked ? selected.FilmBytes : 0);
            progress.Text = "Selected game data   " + Math.Ceiling(bytes / 1048576.0) + " MiB";
        }

        void Changed(object sender, EventArgs e) {
            ++revision;
            selected = null;
            progress.Text = "";
            primary.Enabled = false;
            timer.Stop();
            timer.Start();
        }

        static string Clean(string text) { return text.Trim().Trim('"'); }

        async Task Detect(bool search) {
            int id = ++revision;
            string game = Clean(source.Text), second = Clean(disc.Text), path = Clean(folder.Text);
            primary.Enabled = find.Enabled = false;
            message.Text = "Looking for game files…";
            try {
                bool automatic = search || (game.Length == 0 && second.Length == 0);
                Media data = await Task.Run(() => search ? Media.Find(Media.Locations(path, Player.Here)) :
                    automatic ? Media.Read(Path.Combine(path, "game"), "") : Media.Read(game, second));
                if (IsDisposed || id != revision) return;
                if (automatic && (data.Game != null || data.Startup != null)) {
                    source.Text = data.Source;
                    disc.Text = data.Disc;
                    timer.Stop();
                }
                message.ForeColor = data.Ready ? Sea : Muted;
                message.Text = data.Describe();
                selected = data;
                movies.Enabled = data.Films.Count != 0;
                movies.Checked = wantMovies && movies.Enabled;
                if (Install.IsSetup) primary.Text = File.Exists(Path.Combine(path, Install.Receipt)) ? "&Update" : "&Install";
                primary.Enabled = data.Ready && path.Length > 0;
                ShowSize();
            } catch (Exception error) {
                if (!IsDisposed) message.Text = error.Message;
            } finally {
                if (!IsDisposed) find.Enabled = true;
            }
        }

        async Task Next() {
            if (busy) return;
            string path = Clean(folder.Text), game = Clean(source.Text), other = Clean(disc.Text);
            if (done) {
                try { Player.Play(Path.GetFullPath(path), new string[0]); Close(); }
                catch (Exception error) { MessageBox.Show(this, error.Message, Text); }
                return;
            }
            bool copyFilms = movies.Checked;
            fields.Enabled = primary.Enabled = cancel.Enabled = false;
            busy = true;
            var report = new Progress<string>(s => { if (busy && !IsDisposed) progress.Text = s; });
            try {
                path = Path.GetFullPath(path);
                await Task.Run(() => {
                    Media data = Media.Read(game, other);
                    if (!copyFilms) data.Films.Clear();
                    new Install(path, ((IProgress<string>)report).Report).Run(data);
                });
                done = true;
                try {
                    if (startMenu.Checked) Player.Shortcut(Environment.GetFolderPath(Environment.SpecialFolder.Programs), path);
                    if (desktop.Checked) Player.Shortcut(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), path);
                } catch (Exception error) {
                    MessageBox.Show(this, "Installed successfully. Could not make a shortcut.\n" + error.Message, Text);
                }
                cancel.Text = "Close";
                primary.Text = "&Play";
                progress.Text = "Ready to fly. Next time, open\nPlay OpenHellbender.";
                progress.ForeColor = Sea;
                cancel.DialogResult = DialogResult.OK;
            } catch (Exception error) {
                progress.Text = "Setup stopped. Check the folders and try again.";
                MessageBox.Show(this, error.Message, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
            } finally {
                busy = false;
                fields.Enabled = !done;
                primary.Enabled = cancel.Enabled = true;
                primary.Focus();
            }
        }
    }
}
