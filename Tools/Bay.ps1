param(
    [ValidateSet('Build','Test','Play','Shots','Import','Package','TestPackage')]
    [string]$Action = 'Build',
    [string]$EngineRoot = (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.8').InstalledDirectory
)
$ErrorActionPreference = 'Stop'
$Project = (Resolve-Path "$PSScriptRoot\..\RaceNCheat.uproject").Path
$Editor = "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Logs = "$PSScriptRoot\..\Saved\Logs"
$Flags = @('-nosplash','-NoLiveCoding','-NoP4')
function Invoke-BayCheck([string]$Name, [string[]]$Arguments, [string]$Expected) {
    & $Editor $Project @Flags @Arguments -unattended "-log=$Name.log"
    if ($LASTEXITCODE -ne 0) { throw "$Name failed ($LASTEXITCODE)" }
    $File = Join-Path $Logs "$Name.log"
    if ((Select-String -Path $File -Pattern 'RNC FAILED|Result=\{Fail|Fatal error:') -or
        !(Select-String -Path $File -Pattern $Expected)) { throw "Check $File" }
}
switch ($Action) {
    Build {
        if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close editor instances before building to avoid Live Coding conflicts.'
        }
        & "$EngineRoot\Engine\Build\BatchFiles\Build.bat" RaceNCheatEditor Win64 Development "-Project=$Project" -WaitMutex
        if ($LASTEXITCODE -ne 0) { throw 'Editor build failed' }
    }
    Play { & $Editor $Project @Flags -game -windowed -ResX=1280 -ResY=720 }
    Package {
        if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close editor instances before packaging.'
        }
        & "$EngineRoot\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Project" -nop4 -unattended -utf8output -targetplatform=Win64 -clientconfig=Development -build -cook -stage -pak -package -nodebuginfo -map=/Game/Arcade/SunburstBay
        if ($LASTEXITCODE -ne 0) { throw 'Windows packaging failed' }
    }
    Test {
        Invoke-BayCheck BayTests @('-nullrhi','-nosound','-ExecCmds=Automation RunTests RaceNCheat.Arcade','-TestExit=Automation Test Queue Empty') 'Result=\{Success\}'
        foreach ($Case in 'Drive','Draft','Items') {
            if (!(Select-String -Path "$Logs\BayTests.log" -SimpleMatch "Result={Success} Name={$Case}")) {
                throw "No successful result recorded for $Case"
            }
        }
        Invoke-BayCheck BaySmoke @('-game','-nullrhi','-nosound','-BaySmoke','-ExecCmds=quitafter 90') 'RNC smoke complete'
    }
    TestPackage {
        $Game = (Resolve-Path "$PSScriptRoot\..\Saved\StagedBuilds\Windows\RaceNCheat.exe").Path
        foreach ($Check in 'BaySmoke','BayShots') {
            $LogFile = Join-Path (Resolve-Path $Logs).Path "Windows$Check.log"
            $Launch = @("-$Check",'-unattended','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720',"-abslog=`"$LogFile`"")
            if ($Check -eq 'BaySmoke') { $Launch += @('-nullrhi','-nosound') }
            $Process = Start-Process -FilePath $Game -ArgumentList $Launch -WindowStyle Hidden -PassThru -Wait
            $Marker = if ($Check -eq 'BaySmoke') { 'RNC smoke complete' } else { 'RNC finish car 0' }
            if ($Process.ExitCode -ne 0 -or !(Select-String -Path $LogFile -SimpleMatch $Marker) -or
                (Select-String -Path $LogFile -Pattern 'RNC FAILED|Fatal error:|LogStream.+Failed to read|Failed to find object')) {
                throw "Check $LogFile"
            }
            Write-Output "Packaged $Check passed"
        }
    }
    Shots {
        Invoke-BayCheck BayShots @('-game','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720','-BayShots') 'RNC finish car 0'
    }
    Import {
        foreach ($Script in 'CreateBay','ImportToys') {
            Invoke-BayCheck $Script @('-run=pythonscript',"-script=$PSScriptRoot\$Script.py",'-EnablePlugins=PythonScriptPlugin','-nullrhi','-nosound','-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False') 'LogPython: BAY'
        }
    }
}
