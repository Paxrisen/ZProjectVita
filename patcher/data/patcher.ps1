# Z-Vita Patcher 1.0 - erzeugt aus der eigenen Z.exe die native Z-Vita VPK
# Z-Vita Patcher 1.0 - builds the native Z-Vita VPK from your own Z.exe
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$Data  = Split-Path -Parent $MyInvocation.MyCommand.Path
$Root  = Split-Path -Parent $Data
$Cache = Join-Path $env:LOCALAPPDATA 'Z-Vita-Patcher'
$Work  = Join-Path $Cache 'work'
$KnownHash = 'ED5B16C486824C0761235DBDFFCB3CDA7E9F9DF6188186AEF7F662981A44E43E'   # Z.exe, GOG-Fassung
$PyUrl = 'https://www.python.org/ftp/python/3.12.8/python-3.12.8-embed-amd64.zip'
$SdkFallback = 'https://github.com/vitasdk/autobuilds/releases/download/master-win-v1498/vitasdk-x86_64-w64-mingw32.tar.bz2'

function Say($de, $en) { Write-Host ""; Write-Host "== $de" -ForegroundColor Cyan; Write-Host "   $en" -ForegroundColor DarkGray }
function Fail($de, $en) { Write-Host ""; Write-Host "FEHLER: $de" -ForegroundColor Red; Write-Host "ERROR: $en" -ForegroundColor Red; Read-Host "Enter druecken / press Enter"; exit 1 }
function Run($exe, $argList) {
    try { $p = Start-Process -FilePath $exe -ArgumentList $argList -NoNewWindow -Wait -PassThru }
    catch { Fail "$([IO.Path]::GetFileName($exe)) wurde von Windows blockiert. Intelligente App-Steuerung (Smart App Control) ausschalten, siehe LIESMICH_README.txt." "$([IO.Path]::GetFileName($exe)) was blocked by Windows. Turn off Smart App Control (see README)." }
    if ($p.ExitCode -ne 0) { Fail "$([IO.Path]::GetFileName($exe)) ist fehlgeschlagen (Code $($p.ExitCode))" "$([IO.Path]::GetFileName($exe)) failed (code $($p.ExitCode))" }
}
function Q($s) { return '"' + $s + '"' }

Write-Host "Z-Vita Patcher 1.0" -ForegroundColor Yellow
Write-Host "Dieses Programm uebersetzt DEINE Z.exe in nativen PS-Vita-Code und baut daraus eine VPK."
Write-Host "This tool translates YOUR Z.exe into native PS Vita code and builds a VPK from it."

# ---------------------------------------------------------------- 0. Intelligente App-Steuerung pruefen
try {
    $sac = (Get-ItemProperty -Path 'HKLM:\SYSTEM\CurrentControlSet\Control\CI\Policy' -Name 'VerifiedAndReputablePolicyState' -ErrorAction Stop).VerifiedAndReputablePolicyState
} catch { $sac = 0 }
if ($sac -eq 1) {
    Write-Host ""
    Write-Host "ACHTUNG: Die Intelligente App-Steuerung (Smart App Control) ist eingeschaltet." -ForegroundColor Yellow
    Write-Host "Sie blockiert die VitaSDK-Werkzeuge, der Patcher bricht dann beim Bauen der VPK ab." -ForegroundColor Yellow
    Write-Host "Bitte vorher ausschalten: Windows-Sicherheit > App- & Browsersteuerung > Intelligente App-Steuerung > Aus." -ForegroundColor Yellow
    Write-Host "Wieder einschalten (ohne Neuinstallation) siehe LIESMICH_README.txt." -ForegroundColor Yellow
    Write-Host "WARNING: Smart App Control is ON and will block the VitaSDK tools. Turn it off first (see README)." -ForegroundColor Yellow
    $a = Read-Host "Trotzdem versuchen? / Try anyway? (j/y = ja)"
    if ($a -notmatch '^[jJyY]') { exit 1 }
}

# ---------------------------------------------------------------- 1. Z.exe waehlen
Say "Z.exe auswaehlen" "Select Z.exe"
$exe = $args | Select-Object -First 1
if (-not $exe) {
    $cand = @((Join-Path $Root 'Z.exe'), (Join-Path (Split-Path -Parent $Root) 'Z.exe')) | Where-Object { Test-Path $_ } | Select-Object -First 1
    Add-Type -AssemblyName System.Windows.Forms
    $dlg = New-Object System.Windows.Forms.OpenFileDialog
    $dlg.Title = 'Z.exe (GOG) auswaehlen / select'
    $dlg.Filter = 'Z.exe|Z.exe|EXE|*.exe'
    if ($cand) { $dlg.InitialDirectory = Split-Path -Parent $cand; $dlg.FileName = 'Z.exe' }
    if ($dlg.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { Fail "Keine Datei gewaehlt." "No file selected." }
    $exe = $dlg.FileName
}
if (-not (Test-Path $exe)) { Fail "Datei nicht gefunden: $exe" "File not found: $exe" }
$hash = (Get-FileHash -Algorithm SHA256 $exe).Hash
if ($hash -ne $KnownHash) {
    Write-Host "Achtung: Diese Z.exe ist nicht die getestete GOG-Fassung." -ForegroundColor Yellow
    Write-Host "Warning: this Z.exe is not the tested GOG version." -ForegroundColor Yellow
    Fail "Nur die GOG-Fassung wird unterstuetzt." "Only the GOG version is supported."
} else { Write-Host "   Z.exe erkannt (GOG) / recognized" -ForegroundColor Green }

New-Item -ItemType Directory -Force -Path $Cache | Out-Null
$C2 = Join-Path $env:LOCALAPPDATA 'C2-Vita-Patcher'   # gleiche Werkzeuge schon geladen?
if (Test-Path $Work) { Remove-Item -Recurse -Force $Work }
New-Item -ItemType Directory -Force -Path $Work, (Join-Path $Work 'gen'), (Join-Path $Work 'obj') | Out-Null

# ---------------------------------------------------------------- 2. Werkzeuge laden (einmalig)
$py = Join-Path $Cache 'python\python.exe'
if (-not (Test-Path $py) -and (Test-Path (Join-Path $C2 'python\python.exe'))) { $py = Join-Path $C2 'python\python.exe' }
if (-not (Test-Path $py)) {
    Say "Lade Python (einmalig, ca. 11 MB) ..." "Downloading Python (once, ~11 MB) ..."
    $zip = Join-Path $Cache 'python.zip'
    try { Invoke-WebRequest -Uri $PyUrl -OutFile $zip -UseBasicParsing } catch { Fail "Download von Python fehlgeschlagen. Internetverbindung pruefen." "Python download failed. Check your internet connection." }
    Expand-Archive -Path $zip -DestinationPath (Join-Path $Cache 'python') -Force
    Remove-Item $zip
}
$sdk = Join-Path $Cache 'vitasdk'
if (-not (Test-Path (Join-Path $sdk 'bin\arm-vita-eabi-gcc.exe')) -and (Test-Path (Join-Path $C2 'vitasdk\bin\arm-vita-eabi-gcc.exe'))) { $sdk = Join-Path $C2 'vitasdk' }
$gcc = Join-Path $sdk 'bin\arm-vita-eabi-gcc.exe'
if (-not (Test-Path $gcc)) {
    Say "Lade VitaSDK (einmalig, ca. 150 MB) ..." "Downloading VitaSDK (once, ~150 MB) ..."
    $url = $null
    try {
        $rel = Invoke-RestMethod -Uri 'https://api.github.com/repos/vitasdk/autobuilds/releases?per_page=60' -UseBasicParsing -Headers @{ 'User-Agent' = 'Z-Vita-Patcher' }
        foreach ($r in $rel) {
            if ($r.tag_name -notlike 'master-win-*') { continue }
            $as = $r.assets | Where-Object { $_.name -like '*w64-mingw32*.tar.bz2' } | Select-Object -First 1
            if ($as) { $url = $as.browser_download_url; break }
        }
    } catch { }
    if (-not $url) { $url = $SdkFallback }
    Write-Host "   $url"
    $tb = Join-Path $Cache 'vitasdk.tar.bz2'
    try { Invoke-WebRequest -Uri $url -OutFile $tb -UseBasicParsing } catch { Fail "Download des VitaSDK fehlgeschlagen." "VitaSDK download failed." }
    Say "Entpacke VitaSDK ..." "Extracting VitaSDK ..."
    $tmp = Join-Path $Cache 'sdktmp'
    if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
    New-Item -ItemType Directory -Force -Path $tmp | Out-Null
    # manche Windows-Fassungen haben ein tar ohne bzip2: dann mit Python entpacken / some Windows builds ship tar without bzip2
    $ok = $false
    try { $p = Start-Process -FilePath "$env:SystemRoot\System32\tar.exe" -ArgumentList @('-xjf', (Q $tb), '-C', (Q $tmp)) -NoNewWindow -Wait -PassThru; $ok = ($p.ExitCode -eq 0) } catch { }
    if (-not $ok) {
        Say "tar kann das Archiv nicht lesen, entpacke mit Python (dauert laenger) ..." "tar cannot read the archive, extracting with Python (takes longer) ..."
        Remove-Item -Recurse -Force $tmp; New-Item -ItemType Directory -Force -Path $tmp | Out-Null
        Run $py @((Q (Join-Path $Data 'entpacken.py')), (Q $tb), (Q $tmp))
    }
    $found = Get-ChildItem -Path $tmp -Recurse -Filter 'arm-vita-eabi-gcc.exe' | Select-Object -First 1
    if (-not $found) { Fail "VitaSDK unvollstaendig." "VitaSDK incomplete." }
    if (Test-Path $sdk) { Remove-Item -Recurse -Force $sdk }
    Move-Item -Path (Split-Path -Parent (Split-Path -Parent $found.FullName)) -Destination $sdk
    Remove-Item -Recurse -Force $tmp; Remove-Item $tb
}
$env:VITASDK = $sdk
$env:PATH = (Join-Path $sdk 'bin') + ';' + $env:PATH

# ---------------------------------------------------------------- 3. uebersetzen
Say "Uebersetze Z.exe nach C (ca. 1 Minute) ..." "Translating Z.exe to C (~1 minute) ..."
Run $py @((Q (Join-Path $Data 'recomp_z.py')), (Q $exe), (Q (Join-Path $Work 'gen')))

# ---------------------------------------------------------------- 4. kompilieren (parallel)
$srcs = Get-ChildItem -Path (Join-Path $Work 'gen') -Filter 'z_*.c' | Sort-Object Length -Descending
$ramGB = [math]::Floor((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB)
$jobs = [int][math]::Max(1, [math]::Min([math]::Min([int]$env:NUMBER_OF_PROCESSORS, 4), [math]::Floor(($ramGB - 2) / 2.5)))
Say "Kompiliere $($srcs.Count) Dateien mit $jobs Prozessen (5-20 Minuten) ..." "Compiling $($srcs.Count) files with $jobs processes (5-20 minutes) ..."
$flags = @('-mcpu=cortex-a9', '-mfpu=neon', '-mfloat-abi=hard', '-mthumb', '-O2', '-fno-strict-aliasing', '-fwrapv', '-ffp-contract=off', '-w', ('-I' + (Q $Data)), ('-I' + (Q (Join-Path $Work 'gen'))), '-c')
$logdir = Join-Path $Work 'log'; New-Item -ItemType Directory -Force -Path $logdir | Out-Null
$running = New-Object System.Collections.ArrayList; $done = 0; $objs = @()
function Finish($e) {
    $e.P.WaitForExit()
    $code = $e.P.ExitCode
    if ($code -ne 0 -or -not (Test-Path $e.O)) {
        Write-Host ""; Write-Host "Compiler-Ausgabe / compiler output ($($e.N)):" -ForegroundColor Yellow
        if (Test-Path $e.L) { Get-Content $e.L -Tail 25 | ForEach-Object { Write-Host "   $_" } }
        Fail "Kompilieren von $($e.N) fehlgeschlagen (Code $code). Bitte Bildschirmfoto schicken." "Compiling $($e.N) failed (code $code)."
    }
    $script:done++; Write-Host "   $($script:done) / $($srcs.Count)  ($($e.N))"
}
foreach ($s in $srcs) {
    while ($running.Count -ge $jobs) {
        Start-Sleep -Milliseconds 500
        foreach ($e in @($running)) { if ($e.P.HasExited) { Finish $e; $running.Remove($e) } }
    }
    $o = Join-Path (Join-Path $Work 'obj') ($s.BaseName + '.o'); $objs += $o
    $lg = Join-Path $logdir ($s.BaseName + '.txt')
    $p = Start-Process -FilePath $gcc -ArgumentList ($flags + @((Q $s.FullName), '-o', (Q $o))) -NoNewWindow -PassThru -RedirectStandardError $lg
    $null = $p.Handle   # noetig, sonst liefert PowerShell spaeter keinen ExitCode
    [void]$running.Add([pscustomobject]@{ P = $p; O = $o; L = $lg; N = $s.Name })
}
foreach ($e in @($running)) { Finish $e }

# ---------------------------------------------------------------- 5. linken + VPK bauen
Say "Baue die VPK ..." "Building the VPK ..."
$ob = Join-Path $Data 'obj'
$elf = Join-Path $Work 'zvita.elf'; $velf = Join-Path $Work 'zvita.velf'; $eboot = Join-Path $Work 'eboot.bin'; $sfo = Join-Path $Work 'param.sfo'
$link = @('-mcpu=cortex-a9', '-mfpu=neon', '-mfloat-abi=hard', '-mthumb', '-nostdlib', '-nostartfiles', '-Wl,-q', '-Wl,-z,nocopyreloc', (Q (Join-Path $ob 'z_pre.o')), (Q (Join-Path $ob 'z_main.o')))
$link += ($objs | ForEach-Object { Q $_ })
$link += @('-lgcc', (Q (Join-Path $ob 'z_post.o')), '-o', (Q $elf))
Run $gcc $link
Run (Join-Path $sdk 'bin\vita-elf-create.exe') @((Q $elf), (Q $velf))
Run (Join-Path $sdk 'bin\vita-make-fself.exe') @('-c', (Q $velf), (Q $eboot))
Run (Join-Path $sdk 'bin\vita-mksfoex.exe') @('-s', 'TITLE_ID=ZVIT00001', '-s', 'APP_VER=01.00', 'Z-Vita', (Q $sfo))
$pk = Join-Path $Data 'pkg'
$out = Join-Path $Root 'Z-Vita_1.0.vpk'
if (Test-Path $out) { Remove-Item $out }
$pa = @('-s', (Q $sfo), '-b', (Q $eboot))
foreach ($f in @('icon0.png', 'pic0.png', 'livearea\contents\bg.png', 'livearea\contents\startup.png', 'livearea\contents\template.xml')) {
    $pa += @('-a', ((Q (Join-Path $pk ('sce_sys\' + $f))) + '=sce_sys/' + ($f -replace '\\', '/')))
}
$pa += (Q $out)
Run (Join-Path $sdk 'bin\vita-pack-vpk.exe') $pa

Remove-Item -Recurse -Force $Work
Write-Host ""
Write-Host "FERTIG! Deine VPK: $out" -ForegroundColor Green
Write-Host "DONE! Your VPK: $out" -ForegroundColor Green
Write-Host "Die VPK enthaelt Code aus deiner Z.exe - nur fuer dich, nicht weitergeben."
Write-Host "The VPK contains code from your Z.exe - for your own use only, do not share it."
Read-Host "Enter druecken / press Enter"
