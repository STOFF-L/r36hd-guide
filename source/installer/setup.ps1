# R36HD Apps: installer. INSTALL.bat and UNDO.bat start this file.
# Order: find the card, back it up, copy the apps, check every copied file. It never formats or repairs a card.
param(
    [ValidateSet('install', 'undo')][string]$Mode = 'install',
    [string]$Card = '',                                             # e.g. E:
    [ValidateSet('', 'full', 'quick', 'none')][string]$Backup = '', # empty = ask
    [string]$BackupTo = '',
    [string]$Apps = '',                                             # e.g. 1,3
    [switch]$Yes                                                    # do not ask, for scripts
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$list = @(
    @{ Id = 'media-player'; Name = 'Movies and Music'; Program = 'video_player' },
    @{ Id = 'pdf-reader'; Name = 'PDF Reader'; Program = 'ebook' },
    @{ Id = 'calculator'; Name = 'Calculator'; Program = '' },
    @{ Id = 'file-manager'; Name = 'File Manager'; Program = '' })

function Say($text, $colour = 'Gray') { Write-Host $text -ForegroundColor $colour }
function Ask($question, $default) { if ($Yes) { return $default }; $a = (Read-Host "$question [$default]").Trim(); if ($a) { $a } else { $default } }
function Is-Card($root) { (Test-Path -LiteralPath "$root\cubegm\rockbox.sh") -and (Test-Path -LiteralPath "$root\cubegm\cores\frogui_libretro.so") }
function Is-Program($p) { $s = [IO.File]::OpenRead($p); try { $b = New-Object byte[] 4; [void]$s.Read($b, 0, 4); return ($b[0] -eq 0x7F -and $b[1] -eq 0x45 -and $b[2] -eq 0x4C -and $b[3] -eq 0x46) } finally { $s.Close() } }
function Copy-Checked($from, $to) {
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $to))
    [IO.File]::Copy($from, $to, $true)
    if ((Get-FileHash -LiteralPath $from).Hash -ne (Get-FileHash -LiteralPath $to).Hash) { throw "Copied wrongly: $to" }
}
function Remove-IfThere($p) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force } }
function Set-MenuName($file, $name) {
    $enc = New-Object Text.UTF8Encoding $false, $true
    $old = $enc.GetString([IO.File]::ReadAllBytes($file))
    $new = [regex]::Replace($old, '("(?:app|system)\.rockbox"\s*:\s*)"[^"]*"', ('$1"' + $name + '"'))
    if ($new -cne $old) {
        [IO.File]::WriteAllBytes($file, $enc.GetBytes($new))
        if ($enc.GetString([IO.File]::ReadAllBytes($file)) -cne $new) { throw 'written wrongly' }
    }
    return ($new -match '"app\.rockbox"')
}

function Backup-Card($root, $kind) {
    $default = Join-Path $env:USERPROFILE ('R36HD SD card backup\' + (Get-Date -Format 'yyyy-MM-dd HH-mm-ss'))
    $to = if ($BackupTo) { $BackupTo } else { Ask "`nFolder for the backup? Press Enter for this one" $default }
    $to = [IO.Path]::GetFullPath($to).TrimEnd('\')
    if (($to + '\').StartsWith([IO.Path]::GetFullPath("$root\"), 'OrdinalIgnoreCase')) { throw 'The backup must be on the computer, not on the card itself.' }
    if ((Test-Path -LiteralPath $to) -and @(Get-ChildItem -LiteralPath $to -Force).Count) { throw "This folder is not empty: $to" }
    $skip = 'System Volume Information', '$RECYCLE.BIN'
    $jobs = @()
    if ($kind -eq 'full') {
        $jobs += , @('', $false)
        foreach ($d in Get-ChildItem -LiteralPath "$root\" -Directory -Force | Where-Object { $skip -notcontains $_.Name }) {
            if ($d.Name -eq 'roms') {
                $jobs += , @('roms', $false)
                foreach ($r in Get-ChildItem -LiteralPath $d.FullName -Directory -Force) { $jobs += , @("roms\$($r.Name)", $true) }
            } else { $jobs += , @($d.Name, $true) }
        }
    } else {
        foreach ($d in 'cubegm\saves', 'cubegm\cores\.pcsx4all', 'picoarch', 'frogui\lang') { if (Test-Path -LiteralPath "$root\$d") { $jobs += , @($d, $true) } }
        foreach ($d in '', 'cubegm', 'frogui') { $jobs += , @($d, $false) }
    }
    Say 'Measuring ...'
    $size = 0
    foreach ($j in $jobs) { $size += (Get-ChildItem -LiteralPath "$root\$($j[0])" -File -Force -Recurse:$j[1] -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum }
    $free = (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($to))).AvailableFreeSpace
    if ($size * 1.02 + 200MB -gt $free) { throw ('The backup needs {0:n1} GB, but only {1:n1} GB are free there. Nothing was changed on the card.' -f ($size / 1GB), ($free / 1GB)) }
    Say ('Backing up {0:n1} GB. This can take a long time. Do not take the card out.' -f ($size / 1GB)) 'Cyan'
    [void][IO.Directory]::CreateDirectory($to)
    $log = [IO.Path]::GetTempFileName(); $missing = @(); $failed = $false; $n = 0
    foreach ($j in $jobs) {
        $n++; Write-Host ("  {0,3} of {1}  {2}" -f $n, $jobs.Count, $(if ($j[0]) { $j[0] } else { '(files at the top)' }))
        $from = if ($j[0]) { "$root\$($j[0])" } else { "$root\." }; $dest = if ($j[0]) { "$to\$($j[0])" } else { $to }
        $opt = @('/COPY:DAT', '/DCOPY:T', '/R:0', '/W:0', '/FFT', '/XJ', '/NP', '/NJH', '/NJS', '/NDL', '/NC', '/NS', '/FP')
        if ($j[1]) { $opt += '/E' }
        robocopy $from $dest @opt /MT:4 "/UNILOG:$log" | Out-Null
        if ($LASTEXITCODE -ge 8) { $failed = $true }
        robocopy $from $dest @opt /L "/UNILOG:$log" | Out-Null   # second look: what is still missing or different?
        if ($LASTEXITCODE -ge 8) { $failed = $true }
        $missing += @(Get-Content -LiteralPath $log -Encoding Unicode | ForEach-Object { $_.Trim() } | Where-Object { $_.StartsWith($root, 'OrdinalIgnoreCase') })
    }
    Remove-IfThere $log
    if ($missing.Count -or $failed) {
        $missing | Set-Content -LiteralPath "$to\NOT IN THIS BACKUP.txt" -Encoding UTF8
        Say "`nPart of the card could not be read ($($missing.Count) files). They are not in the backup.`nTheir names are in: $to\NOT IN THIS BACKUP.txt" 'Yellow'
        if ((Ask 'Install anyway? y or n' 'n') -notmatch '^[yY]') { throw 'You chose not to continue. Nothing was changed on the card.' }
    } else { Say "`nThe backup is complete: $to" 'Green' }
}

function Install-Apps($root, $chosen) {
    $from = Join-Path $here 'card'
    if (-not (Test-Path -LiteralPath $from)) { throw 'The folder "files\card" is missing. Unpack the whole ZIP first, then start INSTALL.bat again.' }
    $text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$root\cubegm\cores\frogui_libretro.so"))
    if (-not $text.Contains('app.rockbox')) { throw 'This version of TreeFrogUI has no Rockbox entry in its Apps list. Update TreeFrogUI first. Nothing was changed.' }
    $copy = @()
    foreach ($a in $chosen) {
        foreach ($f in Get-ChildItem -LiteralPath "$from\apps\$($a.Id)" -Recurse -File) { $copy += , @($f.FullName, ($root + $f.FullName.Substring($from.Length))) }
        foreach ($f in Get-ChildItem -LiteralPath (Join-Path $here 'fonts') -File) { $copy += , @($f.FullName, "$root\apps\$($a.Id)\fonts\$($f.Name)") }
        foreach ($f in "roms\rockbox\$($a.Name).app", "roms\rockbox\.res\$($a.Name).png") { $copy += , @("$from\$f", "$root\$f") }
        if ($a.Id -eq 'pdf-reader') { foreach ($f in Get-ChildItem -LiteralPath "$from\roms\Ebook" -File) { if (-not (Test-Path -LiteralPath "$root\roms\Ebook\$($f.Name)")) { $copy += , @($f.FullName, "$root\roms\Ebook\$($f.Name)") } } }
    }
    $copy += , @("$from\apps\my-apps.sh", "$root\apps\my-apps.sh"); $copy += , @("$from\roms\rockbox\Rockbox.app", "$root\roms\rockbox\Rockbox.app")
    $size = 0; foreach ($c in $copy) { $size += (Get-Item -LiteralPath $c[0]).Length }
    if ($size + 60MB -gt (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot("$root\"))).AvailableFreeSpace) { throw 'Not enough room on the card. Nothing was copied.' }
    Say ("`nCopying {0} files, {1:n0} MB. Do not take the card out." -f $copy.Count, ($size / 1MB)) 'Cyan'
    foreach ($c in $copy) { Copy-Checked $c[0] $c[1] }
    foreach ($d in 'roms\videos', 'roms\music', 'roms\Ebook') { [void][IO.Directory]::CreateDirectory("$root\$d") }
    # TreeFrogUI's own entries Videos, Music and Ebook Reader open the new apps. The original programs stay next to them.
    foreach ($a in $chosen | Where-Object { $_.Program }) {
        $prog = "$root\cubegm\$($a.Program)"
        if (Test-Path -LiteralPath $prog) {
            if (Is-Program $prog) { Copy-Checked $prog "$prog.original" }
            if (Test-Path -LiteralPath "$prog.original") { Copy-Checked "$from\apps\$($a.Id)\open-from-menu.sh" $prog }
        }
    }
    # The entry Rockbox of the Apps list becomes My Apps. Rockbox itself stays in there.
    $box = "$root\cubegm\rockbox.sh"
    if ([IO.File]::ReadAllText($box) -notmatch 'MY-APPS') { Copy-Checked $box "$box.original" }
    Copy-Checked "$from\apps\my-apps.sh" $box
    $names = 0
    foreach ($l in @(Get-ChildItem -LiteralPath "$root\frogui\lang\builtin" -Filter *.json -File -ErrorAction SilentlyContinue)) {
        try {
            $keep = "$root\apps\original names\$($l.Name)"
            if (-not (Test-Path -LiteralPath $keep)) { Copy-Checked $l.FullName $keep }
            if (Set-MenuName $l.FullName 'My Apps') { $names++ }
        } catch { Say "The name could not be changed in $($l.Name): $($_.Exception.Message)" 'Yellow' }
    }
    if (-not $names) { Say 'The Apps list still shows the old name "Rockbox". Your apps are in there.' 'Yellow' }
    Say "`nREADY. All files were checked." 'Green'
    Say "1. Windows: right-click the card, choose Eject, then take it out.`n2. Console: open Apps, press Down until you see My Apps."
    Say "`nWhere to put your files on the card:`n  roms\videos   films, with subtitles next to them`n  roms\music    songs`n  roms\Ebook    PDF, books, text, Markdown"
}

function Undo-Apps($root) {
    foreach ($a in $list | Where-Object { $_.Program }) {
        $prog = "$root\cubegm\$($a.Program)"
        if (Test-Path -LiteralPath "$prog.original") {
            if (-not (Is-Program "$prog.original")) { throw "The saved original is damaged: $prog.original. Nothing more was changed." }
            if (-not (Is-Program $prog)) { Copy-Checked "$prog.original" $prog }   # a newer original from an update stays
            Remove-IfThere "$prog.original"
        }
    }
    $box = "$root\cubegm\rockbox.sh"
    if (Test-Path -LiteralPath "$box.original") {
        if ([IO.File]::ReadAllText($box) -match 'MY-APPS') { Copy-Checked "$box.original" $box }
        Remove-IfThere "$box.original"
    }
    foreach ($k in @(Get-ChildItem -LiteralPath "$root\apps\original names" -Filter *.json -File -ErrorAction SilentlyContinue)) {
        $now = "$root\frogui\lang\builtin\$($k.Name)"
        if (Test-Path -LiteralPath $now) {
            $was = [regex]::Match([IO.File]::ReadAllText($k.FullName), '"app\.rockbox"\s*:\s*"([^"]*)"').Groups[1].Value
            if ((Get-Item -LiteralPath $now).Length -and [IO.File]::ReadAllText($now) -match '"app\.rockbox"\s*:\s*"My Apps"') {
                $test = [IO.File]::ReadAllText($k.FullName) -replace '("(?:app|system)\.rockbox"\s*:\s*)"[^"]*"', '$1"My Apps"'
                if ($test -ceq [IO.File]::ReadAllText($now)) { Copy-Checked $k.FullName $now } else { [void](Set-MenuName $now $was) }
            }
        }
        Remove-IfThere $k.FullName
    }
    foreach ($a in $list) {
        Remove-IfThere "$root\roms\rockbox\$($a.Name).app"; Remove-IfThere "$root\roms\rockbox\.res\$($a.Name).png"
        $d = "$root\apps\$($a.Id)"
        if (Test-Path -LiteralPath $d) {
            Get-ChildItem -LiteralPath $d -Force | Where-Object { $_.Name -ne 'data' } | Remove-Item -Recurse -Force -Confirm:$false
        }
    }
    Remove-IfThere "$root\roms\rockbox\Rockbox.app"; Remove-IfThere "$root\apps\my-apps.sh"
    # empty folders go, everything that still holds something stays
    foreach ($d in "$root\roms\rockbox\.res", "$root\apps\original names", ($list | ForEach-Object { "$root\apps\$($_.Id)" }), "$root\apps") {
        foreach ($x in $d) { if ((Test-Path -LiteralPath $x) -and -not @(Get-ChildItem -LiteralPath $x -Force).Count) { Remove-Item -LiteralPath $x -Force } }
    }
    Say "`nDONE. TreeFrogUI is as it was before." 'Green'
    Say 'Your films, music and books were not touched. Bookmarks and settings of the apps stay in the folder "apps" on the card. You may delete that folder.'
}

try {
    Say $(if ($Mode -eq 'undo') { 'R36HD Apps: remove the apps' } else { 'R36HD Apps: install' }) 'Cyan'
    if ($Card) {
        $root = $Card.TrimEnd('\'); if (-not (Is-Card $root)) { throw "There is no TreeFrogUI on $root" }
    } else {
        $found = @(Get-PSDrive -PSProvider FileSystem | Where-Object { $_.Name.Length -eq 1 -and (Is-Card "$($_.Name):") } | ForEach-Object { "$($_.Name):" })
        if (-not $found.Count) { throw 'No SD card with TreeFrogUI found. Put the card into the computer and start again.' }
        if ($found.Count -gt 1) { throw "More than one card found: $($found -join ' '). Take out the others and start again." }
        $root = $found[0]
    }
    Say "SD card found: $root"
    $vol = $null; if ($root -match '^[A-Za-z]:$') { try { $vol = Get-Volume -DriveLetter $root.Substring(0, 1) -ErrorAction Stop } catch { } }
    if ($vol -and "$($vol.HealthStatus)" -ne 'Healthy') {
        Say "`nWARNING: Windows reports errors on this card. Writing to it can damage other files. Make a full backup. A new card is safer.`nThis program repairs nothing." 'Yellow'
        if ((Ask 'Continue? y or n' 'n') -notmatch '^[yY]') { throw 'You chose not to continue. Nothing was changed.' }
    }
    if ($Mode -eq 'undo') {
        if ((Ask 'Remove the four apps and bring back the original ones? y or n' 'y') -notmatch '^[yY]') { throw 'Nothing was changed.' }
        Undo-Apps $root; exit 0
    }
    $kind = $Backup
    if (-not $kind) {
        Say "`nBACK UP FIRST. If something goes wrong, only a backup brings your games and saved games back." 'Yellow'
        Say "  1  Full backup of all files (recommended)`n  2  Quick backup: only saved games, settings and the files that are changed`n  3  No backup, I already have one"
        do { $c = Ask 'Your choice: 1, 2 or 3' '1' } until ($c -match '^[123]$')
        $kind = @{ '1' = 'full'; '2' = 'quick'; '3' = 'none' }[$c]
    }
    $pick = $Apps
    if (-not $pick) {
        Say "`nWhich apps?"; for ($i = 0; $i -lt $list.Count; $i++) { Say ('  {0}  {1}' -f ($i + 1), $list[$i].Name) }
        do { $pick = Ask 'Press Enter for all, or type numbers, for example 1,3' '1,2,3,4' } until ($pick -match '^\s*[1-4](\s*,\s*[1-4])*\s*$')
    }
    $chosen = @($pick -split ',' | ForEach-Object { [int]$_.Trim() } | Sort-Object -Unique | ForEach-Object { $list[$_ - 1] })
    if ($kind -ne 'none') { Backup-Card $root $kind }
    Install-Apps $root $chosen
    exit 0
} catch {
    Say "`nSTOPPED: $($_.Exception.Message)" 'Red'
    exit 1
}
