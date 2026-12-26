# One-click setup for the Hellbender static recompilation.
# Run it by double-clicking Setup-Recompiled.cmd in the repo folder, or Setup-64bit.cmd
# for the 64-bit program. See docs/recompiled.md for manual builds.
#
# It checks the tools, links your copy of the game (your Hellbender folder,
# with HELLBEND.EXE and its PODs) as game\, catalogs HELLBEND.EXE, lifts it to
# C, builds build\hellbender.exe and leaves a shortcut to it in this folder. Catalog and lift
# reuse successful results unless -Force is set. The build is incremental. Everything it does goes to setup.log.
#
#   -X64                                     the 64-bit program on SDL3 instead: build-windows\hellbender.exe
#   -GameDir <folder with HELLBEND.EXE>      skip the question (-Game works too)
#   -Yes                                     answer yes to every install question
#
# The two programs share the game folder, the catalog and the lift, and can
# both be set up. The 32-bit one is compiled with Visual Studio's C++ tools;
# the 64-bit one with zig, CMake and Ninja, three Python packages.
#
# The toolkit is ..\pcrecomp on win32hle-d3d-dx3 (PCRECOMP
# overrides it). Under recomp-launcher (RECOMP_LAUNCHER=1) it never waits for
# Enter, and exit code 0 means the shortcut is there.
param([switch]$Force, [switch]$Yes, [switch]$X64, [Alias('Game')][string]$GameDir = "")
$Game = $GameDir
$Exe = 'build\hellbender.exe'
$Name = 'Hellbender'
if ($X64) { $Exe = 'build-windows\hellbender.exe'; $Name = 'Hellbender 64-bit' }

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Toolkit = $env:PCRECOMP
if (-not $Toolkit) {
  $Toolkit = Join-Path (Split-Path -Parent $Root) 'pcrecomp'
}
$env:PCRECOMP = $Toolkit   # the Python steps read it too
$Log = Join-Path $Root 'setup.log'
Set-Location $Root
function Log($t) { Add-Content -Path $Log -Value $t -Encoding UTF8 }
Log "==== setup $(Get-Date -Format s)"

function Say($t, $c = 'Gray') { Write-Host $t -ForegroundColor $c; Log $t }
function Step($n, $t) { Write-Host ""; Say "[$n/5] $t" 'Cyan' }
function Pause-End { if (-not $Yes -and $env:RECOMP_LAUNCHER -ne '1') { Read-Host "Press Enter to close" | Out-Null } }
function Fail($t) {
  Say ""; Say "Setup stopped: $t" 'Red'
  Say "The details are in $Log. Fix that and run setup again; finished steps are skipped." 'Yellow'
  Pause-End; exit 1
}
trap { Fail "$_" }
function Ask($q) { if ($Yes) { Say "$q yes"; return $true }; $a = Read-Host "$q [Y/n]"; return -not ($a -match '^[nN]') }
function Refresh-Path {
  $env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' + [Environment]::GetEnvironmentVariable('Path', 'User')
}
# Run a program with its output in the log. Windows PowerShell turns a native
# program's stderr into errors, so 'Stop' is off while it runs.
function Exec([string[]]$cmd) {
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  $rest = @($cmd | Select-Object -Skip 1)   # @(): a one-element slice would splat as characters
  & $cmd[0] @rest 2>&1 | ForEach-Object { Log "$_" }
  $code = $LASTEXITCODE
  $ErrorActionPreference = $old
  return $code
}
function Run($what, [string[]]$cmd) {
  Say "  $what..."
  $code = Exec $cmd
  if ($code -ne 0) { Fail "$what failed (exit code $code)." }
}

if ($env:RECOMP_LAUNCHER -ne '1') { Clear-Host }
Say "Hellbender: static recompilation setup$(if ($X64) { ', the 64-bit program' })" 'White'
Say "You need your own Hellbender with HELLBEND.EXE (see docs/recompiled.md), and about 2 GB free."

# ---------------------------------------------------------------- tools
Step 1 "Checking the tools"
# A Python that answers "Python 3.x". The Store's placeholder "python" (the
# one that opens the Store) answers nothing, so asking is the reliable test.
function Find-Python {
  # The per-user install winget makes, before PATH has it.
  $user = @(Get-ChildItem "$env:LOCALAPPDATA\Programs\Python\Python3*\python.exe" -ErrorAction SilentlyContinue | Sort-Object FullName -Descending | ForEach-Object { ,@($_.FullName) })
  foreach ($c in (@(@('py', '-3'), @('python'), @('python3')) + $user)) {
    if (-not (Get-Command $c[0] -ErrorAction SilentlyContinue)) { continue }
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $rest = @($c | Select-Object -Skip 1)
    $v = (& $c[0] @rest --version 2>&1 | Out-String).Trim()
    $ErrorActionPreference = $old
    if ($v -match '^Python 3\.(\d+)' -and [int]$Matches[1] -ge 10) { return ,$c }
  }
  return $null
}
$pyargs = Find-Python
if (-not $pyargs) {
  Say "  Python 3.10 or newer is not installed."
  if (-not (Ask "  Install Python 3.12 now (winget, for your user only, about 30 MB)?")) { Fail "Python 3 is required." }
  if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
    Fail "winget is missing. Install 'App Installer' from the Microsoft Store, or install Python yourself."
  }
  Exec @('winget', 'install', '-e', '--id', 'Python.Python.3.12', '--scope', 'user', '--accept-package-agreements', '--accept-source-agreements') | Out-Null
  Refresh-Path
  $pyargs = Find-Python
  if (-not $pyargs) { Fail "Python installed, but it can't be found. Install Python 3.12 from python.org yourself." }
}
Say "  Python: $($pyargs -join ' ')"

if ((Exec ($pyargs + @('-c', 'import pefile, capstone'))) -ne 0) {
  Say "  The Python packages pefile and capstone are missing (about 20 MB)."
  if (-not (Ask "  Install them now (pip, for your user only)?")) { Fail "pefile and capstone are required." }
  Run "Installing pefile and capstone" ($pyargs + @('-m', 'pip', 'install', '--user', 'pefile', 'capstone'))
}

function Need-Git($for) {
  if (Get-Command git -ErrorAction SilentlyContinue) { return }
  if (-not (Ask "  git is needed to fetch $for. Install Git for Windows now (winget, about 60 MB)?")) { Fail "git is needed to fetch $for." }
  if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { Fail "winget is missing. Install Git for Windows yourself." }
  Exec @('winget', 'install', '-e', '--id', 'Git.Git', '--accept-package-agreements', '--accept-source-agreements') | Out-Null
  Refresh-Path
  if (-not (Get-Command git -ErrorAction SilentlyContinue)) { Fail "Git did not install. Install Git for Windows yourself." }
}

$PcrecompUrl = if ($env:PCRECOMP_URL) { $env:PCRECOMP_URL } else { 'https://github.com/CodaLilitari/pcrecomp' }
$PcrecompBranch = if ($env:PCRECOMP_BRANCH) { $env:PCRECOMP_BRANCH } else { 'win32hle-d3d-dx3' }
if (-not (Test-Path (Join-Path $Toolkit 'tools\lift\lift32.py'))) {
  Say "  The pcrecomp toolkit is not beside this folder ($Toolkit)."
  Need-Git 'pcrecomp'
  if (-not (Ask "  Download it now (git, about 20 MB)?")) { Fail "pcrecomp is required at $Toolkit." }
  Run "Cloning pcrecomp ($PcrecompUrl @ $PcrecompBranch)" @('git', 'clone', '--depth', '1', '-b', $PcrecompBranch, $PcrecompUrl, $Toolkit)
}
# The toolkit changes this game needs, each found by a line it adds.
$need = @(@('the headless desktop', 'runtime\native32\native32.c', 'native32_headless'),
          @('the shared module loader', 'runtime\native32\modules32.c', 'native32_modules_map'),
          @('the shared presenter', 'cmake\pcrecomp_present.cmake', 'pcrecomp_present'),
          @('the shared lift driver', 'tools\lift\drive32.py', 'lift_image'),
          @('the RTTI seeds', 'tools\cpp\rtti.py', '--seeds'),
          @('the headless paint (#254)', 'runtime\native32\codepage.c', 'g_headless_funcs'),
          @('the MCI CD audio player', 'runtime\native32\mcicd32.c', 'native32_cdaudio'),
          @('the CDDA BIN/CUE mixer', 'runtime\cdda\cdda.c', 'cdda_open'),
          @('the DirectPlay 1.0 SP', 'runtime\native32\dplay1_sp.c', 'dplay1_sp_set_bind'),
          @('the native32 Win11 stack fix', 'runtime\native32\native32.c', 'is_in_place_arg'))
if ($X64) { $need += @(@('win32hle on Windows', 'runtime\win32hle\win\socket.c', 'WSAStartup'),
                       @('the message boxes', 'runtime\win32hle\user32.c', 'p_MessageBox'),
                       @('drawing on the graphics card', 'runtime\win32hle\win32hle.h', 'hle_d3d_layer_hook')) }
function Missing { @($need | Where-Object {
  $f = Join-Path $Toolkit $_[1]
  -not ((Test-Path $f) -and (Select-String -Path $f -Pattern $_[2] -SimpleMatch -Quiet)) } | ForEach-Object { $_[0] }) }
$missing = Missing
if ($missing) {
  Fail "your pcrecomp at $Toolkit is missing $($missing -join ', '). Update it to $PcrecompBranch (git -C `"$Toolkit`" checkout $PcrecompBranch; git -C `"$Toolkit`" pull), or point PCRECOMP at a checkout that has it."
}
Say "  pcrecomp: $Toolkit"

# Visual Studio 2022/18 or its Build Tools, with the C++ x86 compiler; CMake and
# Ninja ship inside that workload, so build.cmd needs nothing else.
function Find-VS {
  foreach ($p in @("${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe",
                   "$env:ProgramFiles\Microsoft Visual Studio\Installer\vswhere.exe")) {
    if (Test-Path $p) {
      $vs = & $p -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
      if ($vs) { return $vs }
    }
  }
  foreach ($d in (Get-ChildItem "$env:ProgramFiles\Microsoft Visual Studio\18", "$env:ProgramFiles\Microsoft Visual Studio\2022", "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022" -Directory -ErrorAction SilentlyContinue)) {
    if (Test-Path "$($d.FullName)\VC\Auxiliary\Build\vcvarsall.bat") { return $d.FullName }
  }
  return $null
}
if ($X64) {
  # zig (a C compiler with Windows' headers and libraries), CMake and Ninja
  # are Python packages; SDL3 comes from GitHub while it builds.
  Need-Git 'SDL3'
  $BuildWindows = $pyargs + @('tools\build_windows.py', '--recompiled')
  if ((Exec ($BuildWindows + @('--check'))) -ne 0) {
    Say "  The C compiler (zig), CMake or Ninja are missing: Python packages, about 150 MB to download, 500 MB on disk."
    if (-not (Ask "  Install them now (pip, for your user only)?")) { Fail "zig, CMake and Ninja are required." }
    Run "Installing zig, CMake and Ninja" ($BuildWindows + @('--check', '--install'))
  }
  Say "  C compiler: zig"
} else {
  if (-not (Find-VS)) {
    Say "  Visual Studio 2022 with the C++ tools is not installed. The recompiled game is C, and this is the compiler."
    if (-not (Ask "  Install the Visual Studio 2022 Build Tools with the C++ workload now (winget, about 3 GB)?")) { Fail "a C compiler (Visual Studio 2022 C++) is required." }
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { Fail "winget is missing. Install Visual Studio 2022 Build Tools with 'Desktop development with C++' yourself." }
    Exec @('winget', 'install', '-e', '--id', 'Microsoft.VisualStudio.2022.BuildTools', '--accept-package-agreements', '--accept-source-agreements',
           '--override', '--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended') | Out-Null
    if (-not (Find-VS)) { Fail "the Build Tools did not install. Install Visual Studio 2022 with 'Desktop development with C++' yourself." }
  }
  Say "  C compiler: $(Find-VS)"
}

# ---------------------------------------------------------------- the game
# The game is linked, not copied: game\ is a junction to your install.
Step 2 "Linking your copy of the game as game\"
# HELLBEND.EXE, with STARTUP.POD in system\ (an install, or the CD's files
# copied out). GAME.POD and the movies (system\Story) may stay on the CD: the
# game reads [CD-ROM] in system\HELLBEND.INI, and the host answers it with the
# game folder's own copies when the drive it names is gone.
function Is-HB($d) {
  (Test-Path (Join-Path $d 'HELLBEND.EXE')) -and (Test-Path (Join-Path $d 'system\STARTUP.POD'))
}
if ((Is-HB 'game') -and -not $Game) {
  Say "  Already there (skipping)."
} else {
  $Game = $Game.Trim('"', ' ')
  if (-not $Game) {
    $look = @("$env:ProgramFiles\Microsoft Games\Hellbender", "${env:ProgramFiles(x86)}\Microsoft Games\Hellbender") +
            @(Get-PSDrive -PSProvider FileSystem | ForEach-Object { $_.Root; Join-Path $_.Root 'HELLBEND'; Join-Path $_.Root 'Hellbender' })
    foreach ($d in $look) {
      if (Is-HB $d) { $Game = $d; Say "  Found Hellbender in $Game"; break }
    }
  }
  if (-not $Game -and $Yes) { Fail "Hellbender wasn't found. Give its folder with -GameDir." }
  while (-not $Game) {
    $Game = (Read-Host "  Where is Hellbender? The folder with HELLBEND.EXE").Trim('"', ' ')
  }
  if (-not (Is-HB $Game)) { Fail "$Game has no HELLBEND.EXE with system\STARTUP.POD. Point it at your Hellbender folder." }
  $Game = (Get-Item -LiteralPath $Game).FullName
  $existing = Get-Item -LiteralPath 'game' -Force -ErrorAction SilentlyContinue
  if ($existing -and $existing.FullName -ne $Game -and $existing.Target -notcontains $Game) {
    if ($existing.LinkType -ne 'Junction') { Fail "game is not a junction. Move it yourself before relinking." }
    [System.IO.Directory]::Delete($existing.FullName, $false)
    $existing = $null
  }
  if (-not $existing) {
    New-Item -ItemType Junction -Path 'game' -Target $Game | Out-Null
  }
}
if (-not (Test-Path 'game\system\GAME.POD')) { Say "  No system\GAME.POD in the game folder: the game will want its CD in the drive." 'Yellow' }
if (-not (Test-Path 'game\system\Story')) { Say "  No system\Story (the movies) in the game folder: they play from the CD, or not at all." 'Yellow' }

# ---------------------------------------------------------------- catalog
Step 3 "Finding every function (about a minute)"
$catalogArgs = @('tools\catalog.py')
$liftArgs = @('run_lift.py')
if ($Force) { $catalogArgs += '--force' } else { $liftArgs += '--if-needed' }
Run "Checking the function catalog" ($pyargs + $catalogArgs)

Step 4 "Recompiling to C, then building $Exe (several minutes)"
Run "Checking the lift" ($pyargs + $liftArgs)
$env:PCRECOMP = ($Toolkit -replace '\\', '/')
if ($X64) { Run "Compiling (the first time also SDL3, from GitHub, about 120 MB)" $BuildWindows }
else { Run "Compiling" @('cmd', '/d', '/c', "`"$Root\build.cmd`"") }

# ---------------------------------------------------------------- shortcut
Step 5 "Making the shortcut"
$lnk = Join-Path $Root "$Name.lnk"
$sh = New-Object -ComObject WScript.Shell
$s = $sh.CreateShortcut($lnk)
$s.TargetPath = Join-Path $Root $Exe
$s.Arguments = '--run'
$s.WorkingDirectory = $Root
$s.IconLocation = (Join-Path $Root 'game\HELLBEND.EXE') + ',0'
$s.Save()
Say "  $lnk"

if (-not (Test-Path $lnk)) { Fail "the shortcut was not made." }
$packed = $X64 -and (Exec ($pyargs + @('tools\make_mcpb.py'))) -eq 0
Write-Host ""
Say "Done. Double-click '$Name' in this folder to play." 'Green'
if ($packed) { Say "For Claude to play it too, install 'OpenHellbender for Claude.mcpb' in its app (docs\agent.md says how)." }
Pause-End
exit 0
