param([string]$Script, [string]$Log)
# like run_ue.ps1 but WITH a renderer (needed to compile materials)
$proj="C:\Users\ziv27\Documents\Unreal Projects\TheScythe"
$p = Start-Process -FilePath "C:\Users\ziv27\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList "`"$proj\MyProject3.uproject`" -unattended -nosplash -nosound -AllowCommandletRendering -ExecutePythonScript=`"$Script`" -abslog=$Log" -PassThru
$p.WaitForExit(500000) | Out-Null
"exit " + $p.ExitCode
