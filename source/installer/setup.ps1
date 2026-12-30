# TreeFrogUI Apps: installer. INSTALL.bat, UPDATE.bat, UNDO.bat and SET THE CLOCK.bat start this file.
# Order: find the card, back it up, copy the apps, check every copied file. It never formats or repairs a card.
param(
    [ValidateSet('install', 'update', 'undo', 'clock')][string]$Mode = 'install',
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
    @{ Id = 'file-manager'; Name = 'File Manager'; Program = '' },
    @{ Id = 'text-editor'; Name = 'Text Editor'; Program = '' },
    @{ Id = 'battery-care'; Name = 'Battery Care'; Program = '' },
    @{ Id = 'charging'; Name = 'Charging'; Program = '' },
    @{ Id = 'clock'; Name = 'Clock'; Program = '' },
    @{ Id = 'calendar'; Name = 'Calendar'; Program = '' },
    @{ Id = 'dictionary'; Name = 'Dictionary'; Program = '' })
$retired = @(@{ Id = 'usb-connection'; Name = 'USB Connection' })   # was in 2.0 and 2.1, taken out: nobody could show that the cable is harmless
$light = 'clock', 'calendar', 'dictionary', 'charging'   # these do not need the big font for Chinese, Japanese and Korean
$new = '@VERSION@'

function Say($text, $colour = 'Gray') { Write-Host $text -ForegroundColor $colour }
function Ask($question, $default) { if ($Yes) { return $default }; $a = (Read-Host "$question [$default]").Trim(); if ($a) { $a } else { $default } }
function Is-Card($root) { (Test-Path -LiteralPath "$root\cubegm\rockbox.sh") -and (Test-Path -LiteralPath "$root\cubegm\cores\frogui_libretro.so") }
function Is-Program($p) { $s = [IO.File]::OpenRead($p); try { $b = New-Object byte[] 4; [void]$s.Read($b, 0, 4); return ($b[0] -eq 0x7F -and $b[1] -eq 0x45 -and $b[2] -eq 0x4C -and $b[3] -eq 0x46) } finally { $s.Close() } }
function Test-Readable($p) { try { $s = [IO.File]::OpenRead($p); try { $b = New-Object byte[] 65536; while ($s.Read($b, 0, $b.Length) -gt 0) { }; return $true } finally { $s.Close() } } catch { $e = $_.Exception; while ($e.InnerException) { $e = $e.InnerException }; return ($e.HResult -band 0xFFFF) -in 2, 3, 5, 32, 33 } }   # not there, not allowed or in use is not "damaged"
function Move-Aside($p) {   # a damaged file of these apps goes into apps\damaged and is never touched again; nothing is repaired or deleted
    $m = $p.LastIndexOf('\apps\'); if ($m -lt 0) { return $false }
    $d = $p.Substring(0, $m) + '\apps\damaged'; $n = 0
    try { [void][IO.Directory]::CreateDirectory($d); do { $to = '{0}\{1:000} {2}' -f $d, $n++, (Split-Path -Leaf $p) } while (Test-Path -LiteralPath $to); [IO.File]::Move($p, $to); return $true } catch { }
    # Windows does not move a damaged file. Then its folder goes aside, and everything else in it comes back into a new folder of the same name.
    $dir = Split-Path -Parent $p; if ($dir -notmatch '\\apps\\[^\\]+\\data(\\|$)') { return $false }
    try { $n = 0; do { $to = '{0}\{1:000} {2}' -f $d, $n++, (Split-Path -Leaf $dir) } while (Test-Path -LiteralPath $to); [IO.Directory]::Move($dir, $to) } catch { return $false }
    [void][IO.Directory]::CreateDirectory($dir); $leaf = Split-Path -Leaf $p
    foreach ($c in @(Get-ChildItem -LiteralPath $to -Force)) { if ($c.Name -ne $leaf) { try { if ($c.PSIsContainer) { [IO.Directory]::Move($c.FullName, "$dir\$($c.Name)") } else { [IO.File]::Move($c.FullName, "$dir\$($c.Name)") } } catch { } } }
    return $true
}
function Copy-Checked($from, $to) {
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $to))
    $hash = (Get-FileHash -LiteralPath $from).Hash
    if ((Test-Path -LiteralPath $to) -and -not (Test-Readable $to)) { [void](Move-Aside $to) }
    if ((Test-Path -LiteralPath $to) -and (Get-Item -LiteralPath $to -Force).Length -eq (Get-Item -LiteralPath $from -Force).Length -and (Get-FileHash -LiteralPath $to).Hash -eq $hash) { return }   # already the same
    $tmp = "$to.new~"   # the old file stays until the new one is complete and checked
    [IO.File]::Copy($from, $tmp, $true)
    if ((Get-FileHash -LiteralPath $tmp).Hash -ne $hash) { Remove-IfThere $tmp; throw "Copied wrongly: $to" }
    Remove-IfThere $to
    [IO.File]::Move($tmp, $to)
}
function Version-On($root, $a) {   # '' = not installed; version 1.0 had no version file
    $d = "$root\apps\$($a.Id)"
    if (-not (Test-Path -LiteralPath "$d\run.sh")) { return '' }
    if (Test-Path -LiteralPath "$d\version.txt") { $v = [IO.File]::ReadAllText("$d\version.txt").Trim(); if ($v -match '^\d+(\.\d+)+$') { return $v } }
    return '1.0'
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

function Set-Helper($root, $on) {   # one line in TreeFrogUI's start file starts the small helpers in apps\system: battery picture, Charging, back to My Apps
    $f = "$root\cubegm\zhijack.sh"; if (-not (Test-Path -LiteralPath $f)) { return $false }
    $enc = [Text.Encoding]::GetEncoding(28591); $old = $enc.GetString([IO.File]::ReadAllBytes($f))
    $clean = [regex]::Replace($old, '(?m)^[^\n]*# MY-APPS[^\n]*\n', ''); $new = $clean; $ok = $true
    if ($on) {
        $ok = [regex]::Matches($clean, '(?m)^ITER=0\r?$').Count -eq 1
        $line = '[ -f /mnt/sdcard/apps/system/watch.sh ] && /bin/sh /mnt/sdcard/apps/system/watch.sh >/dev/null 2>&1 & [ -f /mnt/sdcard/apps/system/menu.sh ] && cp /mnt/sdcard/apps/system/menu.sh /tmp/tfm_menu && [ "$(tail -n 1 /tmp/tfm_menu)" = "# end" ] && chmod 700 /tmp/tfm_menu && PICOARCH=/tmp/tfm_menu # MY-APPS'
        if ($ok) { $new = [regex]::Replace($clean, '(?m)^ITER=0(\r?)$', { param($m) "$line`nITER=0$($m.Groups[1].Value)" }) }
    }
    if ($new -cne $old) {
        $tmp = [IO.Path]::GetTempFileName()
        try {
            if ($on) { [IO.File]::WriteAllBytes($tmp, $enc.GetBytes($clean)); Copy-Checked $tmp "$f.original" }
            [IO.File]::WriteAllBytes($tmp, $enc.GetBytes($new)); Copy-Checked $tmp $f
        } finally { Remove-IfThere $tmp }
    }
    if (-not $on) { Remove-IfThere "$f.original" }
    return $ok
}
function Remove-App($root, $a) {   # the folder "data" with the settings stays
    Remove-IfThere "$root\roms\rockbox\$($a.Name).app"; Remove-IfThere "$root\roms\rockbox\.res\$($a.Name).png"
    $d = "$root\apps\$($a.Id)"
    if (Test-Path -LiteralPath $d) {
        Get-ChildItem -LiteralPath $d -Force | Where-Object { $_.Name -ne 'data' } | Remove-Item -Recurse -Force -Confirm:$false
        if (-not @(Get-ChildItem -LiteralPath $d -Force).Count) { Remove-Item -LiteralPath $d -Force }
    }
}

function Set-Clock($root) {   # the console has no clock that runs while it is off: it starts with the time in this file
    $t = (Get-Date).AddMinutes(1)   # the card needs about a minute to get back into the console
    $s = $t.ToString('yyyy-MM-dd HH:mm:ss', [Globalization.CultureInfo]::InvariantCulture) + "`n"
    [void][IO.Directory]::CreateDirectory("$root\apps")
    foreach ($f in "$root\cubegm\time_save.txt", "$root\apps\set-time.txt") { [IO.File]::WriteAllText($f, $s, [Text.Encoding]::ASCII); if ([IO.File]::ReadAllText($f) -cne $s) { throw "Written wrongly: $f" } }
    Say "The clock of the console will start with the computer's time: $($s.Substring(0, 16))"
}

function Backup-Card($root, $kind) {
    $default = Join-Path $env:USERPROFILE ('TreeFrogUI SD card backup\' + (Get-Date -Format 'yyyy-MM-dd HH-mm-ss'))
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
        foreach ($d in 'cubegm\saves', 'cubegm\cores\.pcsx4all', 'picoarch', 'frogui\lang', 'apps', 'roms\rockbox') { if (Test-Path -LiteralPath "$root\$d") { $jobs += , @($d, $true) } }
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
    $had = @($list | Where-Object { Version-On $root $_ }).Count
    $from = Join-Path $here 'card'
    if (-not (Test-Path -LiteralPath $from)) { throw 'The folder "files\card" is missing. Unpack the whole ZIP first, then start again.' }
    $text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$root\cubegm\cores\frogui_libretro.so"))
    if (-not $text.Contains('app.rockbox')) { throw 'This version of TreeFrogUI has no Rockbox entry in its Apps list. Update TreeFrogUI first. Nothing was changed.' }
    $copy = @()
    foreach ($a in $chosen) {
        foreach ($f in Get-ChildItem -LiteralPath "$from\apps\$($a.Id)" -Recurse -File) { $copy += , @($f.FullName, ($root + $f.FullName.Substring($from.Length))) }
        foreach ($f in Get-ChildItem -LiteralPath (Join-Path $here 'fonts') -File) { if ($light -contains $a.Id -and $f.Name -like 'DroidSans*') { continue }; $copy += , @($f.FullName, "$root\apps\$($a.Id)\fonts\$($f.Name)") }
        foreach ($f in "roms\rockbox\$($a.Name).app", "roms\rockbox\.res\$($a.Name).png") { $copy += , @("$from\$f", "$root\$f") }
        if ($a.Id -eq 'pdf-reader') { foreach ($f in Get-ChildItem -LiteralPath "$from\roms\Ebook" -File) { if (-not (Test-Path -LiteralPath "$root\roms\Ebook\$($f.Name)")) { $copy += , @($f.FullName, "$root\roms\Ebook\$($f.Name)") } } }
    }
    foreach ($f in Get-ChildItem -LiteralPath "$from\apps\system" -File) { $copy += , @($f.FullName, "$root\apps\system\$($f.Name)") }
    $copy += , @("$from\apps\my-apps.sh", "$root\apps\my-apps.sh"); $copy += , @("$from\roms\rockbox\Rockbox.app", "$root\roms\rockbox\Rockbox.app")
    $size = 0; foreach ($c in $copy) { $size += (Get-Item -LiteralPath $c[0]).Length }
    if ($size + 60MB -gt (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot("$root\"))).AvailableFreeSpace) { throw 'Not enough room on the card. Nothing was copied.' }
    Say ("`nCopying {0} files, {1:n0} MB. Do not take the card out." -f $copy.Count, ($size / 1MB)) 'Cyan'
    # settings, lists and pictures of the apps that cannot be read any more would lock the card on the console (Linux makes it read only)
    $bad = @(); if (Test-Path -LiteralPath "$root\apps") {
        $own = @(Get-ChildItem -LiteralPath "$root\apps" -File -Force) + @($list | ForEach-Object { "$root\apps\$($_.Id)\data" } | Where-Object { Test-Path -LiteralPath $_ } | ForEach-Object { Get-ChildItem -LiteralPath $_ -Recurse -File -Force -ErrorAction SilentlyContinue })
        $bad = @($own | Where-Object { $_.FullName -notlike '*\Trash\*' -and -not (Test-Readable $_.FullName) })
    }
    if ($bad.Count) { $ok = @($bad | Where-Object { -not (Test-Path -LiteralPath $_.FullName) -or (Move-Aside $_.FullName) }).Count; Say "$ok of $($bad.Count) damaged files of the apps were put into apps\damaged. The apps make new ones." 'Yellow' }
    foreach ($c in $copy) { Copy-Checked $c[0] $c[1] }
    Remove-IfThere "$root\apps\charging\watch.sh"; Remove-IfThere "$root\apps\charging\charge_watch"   # they are in apps\system since 2.3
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
    foreach ($a in $retired) { if (Test-Path -LiteralPath "$root\apps\$($a.Id)\run.sh") { Remove-App $root $a; Say "$($a.Name) was taken out: it is not proven that the cable is harmless. Use a card reader." 'Yellow' } }
    if (-not (Set-Helper $root $true)) { Say 'This version of TreeFrogUI starts differently. The apps work, but the big battery picture stays, Charging does not open by itself and the menu does not return to My Apps.' 'Yellow' }
    Copy-Checked "$from\apps\version.txt" "$root\apps\version.txt"
    Say "`nREADY. All files were checked. Version on the card: $new" 'Green'
    Set-Clock $root
    if ($had) { Say 'Your settings, bookmarks, playlists and positions were kept.' }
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
    [void](Set-Helper $root $false)
    foreach ($a in $list + $retired) { Remove-App $root $a }
    Remove-IfThere "$root\roms\rockbox\Rockbox.app"; Remove-IfThere "$root\apps\my-apps.sh"; Remove-IfThere "$root\apps\version.txt"; Remove-IfThere "$root\apps\set-time.txt"
    foreach ($x in 'watch.sh', 'menu.sh', 'back.so', 'charge_watch') { Remove-IfThere "$root\apps\system\$x" }
    # empty folders go, everything that still holds something stays
    foreach ($d in "$root\apps\system", "$root\roms\rockbox\.res", "$root\apps\original names", ($list | ForEach-Object { "$root\apps\$($_.Id)" }), "$root\apps") {
        foreach ($x in $d) { if ((Test-Path -LiteralPath $x) -and -not @(Get-ChildItem -LiteralPath $x -Force).Count) { Remove-Item -LiteralPath $x -Force } }
    }
    Say "`nDONE. TreeFrogUI is as it was before." 'Green'
    Say 'Your films, music and books were not touched. Bookmarks and settings of the apps stay in the folder "apps" on the card. You may delete that folder.'
}

try {
    Say "Apps for TreeFrogUI, version ${new}: $(if ($Mode -eq 'undo') { 'remove the apps' } elseif ($Mode -eq 'clock') { 'set the clock' } else { $Mode })" 'Cyan'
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
    if ($Mode -eq 'clock') {
        Set-Clock $root
        Say "`nREADY. Eject the card, put it into the console and switch it on soon. It can be a minute wrong.`nCorrect it in the app Clock with the button X." 'Green'; exit 0
    }
    if ($Mode -eq 'undo') {
        if ((Ask 'Remove the apps and bring back the original ones? y or n' 'y') -notmatch '^[yY]') { throw 'Nothing was changed.' }
        Undo-Apps $root; exit 0
    }
    # what is on the card, and what would change
    $here2 = @(); Say ''
    foreach ($a in $list) {
        $v = Version-On $root $a
        if ($v) { $here2 += $a; if ([version]$v -gt [version]$new) { $newer = $true } }
        Say ('  {0,-18} {1}' -f $a.Name, $(if (-not $v) { "not on the card  (new: $new)" } elseif ([version]$v -lt [version]$new) { "$v  ->  $new" } else { "$v" })) $(if ($v -and [version]$v -ge [version]$new) { 'DarkGray' } else { 'White' })
    }
    if ($newer -and (Ask "`nThe card has a NEWER version than this download. Go back to ${new}? y or n" 'n') -notmatch '^[yY]') { throw 'The card has a newer version than this download. Nothing was changed.' }
    if ($Mode -eq 'update' -and -not $here2.Count) { Say "`nThere are no apps on this card yet, so this is a first installation." 'Yellow'; $Mode = 'install' }
    $kind = $Backup
    if (-not $kind) {
        Say "`nBACK UP FIRST. If something goes wrong, only a backup brings your games and saved games back." 'Yellow'
        Say "  1  Full backup of all files$(if ($Mode -eq 'install') { ' (recommended)' })`n  2  Quick backup: only saved games, settings, the apps and the files that are changed`n  3  No backup, I already have one"
        do { $c = Ask 'Your choice: 1, 2 or 3' $(if ($Mode -eq 'update') { '2' } else { '1' }) } until ($c -match '^[123]$')
        $kind = @{ '1' = 'full'; '2' = 'quick'; '3' = 'none' }[$c]
    }
    $pick = $Apps
    if (-not $pick -and $Mode -eq 'update') {
        $nums = @(1..$list.Count | Where-Object { $here2 -contains $list[$_ - 1] }); $add = @(1..$list.Count | Where-Object { $nums -notcontains $_ })
        if ($add.Count -and (Ask "`nAlso add the apps you do not have yet ($(($add | ForEach-Object { $list[$_ - 1].Name }) -join ', '))? y or n" 'y') -match '^[yY]') { $nums += $add }
        $pick = $nums -join ','
    }
    if (-not $pick) {
        Say "`nWhich apps?"; for ($i = 0; $i -lt $list.Count; $i++) { Say ('  {0,2}  {1}' -f ($i + 1), $list[$i].Name) }
        do { $pick = Ask 'Press Enter for all, or type numbers, for example 1,3' ((1..$list.Count) -join ',') } until ($pick -match '^\s*([1-9]|10)(\s*,\s*([1-9]|10))*\s*$')
    }
    $chosen = @($pick -split ',' | ForEach-Object { [int]$_.Trim() } | Sort-Object -Unique | ForEach-Object { $list[$_ - 1] })
    if ($kind -ne 'none') { Backup-Card $root $kind }
    Install-Apps $root $chosen
    exit 0
} catch {
    Say "`nSTOPPED: $($_.Exception.Message)" 'Red'
    exit 1
}
