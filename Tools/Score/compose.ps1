# Renders Dead Ledger's original score and sound effects to Audio\*.wav (a minute or two).
# Then import them with Tools\import_audio.py (see README).
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$out = Join-Path (Split-Path -Parent (Split-Path -Parent $here)) 'Audio'

$cp = New-Object System.CodeDom.Compiler.CompilerParameters
$cp.CompilerOptions = '/optimize+'
$cp.GenerateInMemory = $true
Add-Type -TypeDefinition (Get-Content -Raw (Join-Path $here 'Composer.cs')) -CompilerParameters $cp

$sw = [Diagnostics.Stopwatch]::StartNew()
[Composer]::Run($out)
[Composer]::Report
"Rendered to $out in $([int]$sw.Elapsed.TotalSeconds) s"
