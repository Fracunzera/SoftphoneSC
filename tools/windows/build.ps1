# build.ps1 - Prepara MSYS2 e Inno Setup, y compila el Softphone Santa Cruz para Windows.
# Ejecutar: powershell -NoExit -ExecutionPolicy Bypass -File build.ps1
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'      # acelera Invoke-WebRequest
$base = Split-Path -Parent $MyInvocation.MyCommand.Path
$log = Join-Path $base 'build.log'
Set-Content -Path $log -Value "Inicio: $(Get-Date)" -Encoding utf8
# Corre un comando de MSYS2 sin que PowerShell tome su stderr como error
function Msys($cmd) {
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    & 'C:\msys64\usr\bin\bash.exe' -lc $cmd *>> $log
    $code = $LASTEXITCODE; $ErrorActionPreference = $old
    if ($code -ne 0) { throw "Falló en MSYS2 ($code): $cmd" }
}
function Log($m) { $l = "=== [$(Get-Date -Format HH:mm:ss)] $m ==="; Write-Host $l -ForegroundColor Cyan; Add-Content -Path $log -Value $l -Encoding utf8 }

try {
    New-Item -ItemType Directory -Force -Path C:\dev | Out-Null
    $bash = 'C:\msys64\usr\bin\bash.exe'

    if (-not (Test-Path $bash)) {
        Log 'Descargando MSYS2'
        $sfx = 'C:\dev\msys2-base.sfx.exe'
        Invoke-WebRequest 'https://github.com/msys2/msys2-installer/releases/download/nightly-x86_64/msys2-base-x86_64-latest.sfx.exe' -OutFile $sfx
        Log 'Instalando MSYS2 en C:\msys64'
        Start-Process -FilePath $sfx -ArgumentList '-y', '-oC:\' -Wait
        Log 'Inicializando MSYS2'
        Msys 'true'
    } else { Log 'MSYS2 ya instalado' }

    Log 'Actualizando MSYS2 (pacman -Syu, dos pasadas)'
    Msys 'true'                                  # completa el primer inicio si quedó a medias
    Msys 'pacman -Syu --noconfirm || true'   # puede cerrar bash al actualizar el núcleo
    Msys 'pacman -Syu --noconfirm'

    if (-not (Test-Path 'C:\dev\inno\ISCC.exe')) {
        Log 'Descargando Inno Setup 6'
        $is = 'C:\dev\innosetup.exe'
        Invoke-WebRequest 'https://jrsoftware.org/download.php/is.exe' -OutFile $is
        Log 'Instalando Inno Setup en C:\dev\inno'
        Start-Process -FilePath $is -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/CURRENTUSER', '/DIR=C:\dev\inno' -Wait
    } else { Log 'Inno Setup ya instalado' }

    Log 'Copiando el proyecto a C:\dev\softphone-sc'
    robocopy (Join-Path $base 'softphone-sc') 'C:\dev\softphone-sc' /MIR /XD build /NFL /NDL /NJH /NJS | Out-Null

    Log 'Compilando (sigue en build.log)'
    $env:MSYSTEM = 'UCRT64'
    $env:CHERE_INVOKING = '1'
    $ErrorActionPreference = 'Continue'
    & $bash -l /c/dev/softphone-sc/tools/windows/build.sh $base
    $ErrorActionPreference = 'Stop'
    if ($LASTEXITCODE -ne 0) { throw "La compilación falló (código $LASTEXITCODE). Ver build.log" }
    Write-Host "`nLISTO. El instalador y la versión portable quedaron en $base" -ForegroundColor Green
}
catch {
    $msg = "ERROR: $($_.Exception.Message)"
    Write-Host $msg -ForegroundColor Red
    Add-Content -Path $log -Value $msg -Encoding utf8
}
