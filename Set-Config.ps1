<# Points Player 1's right stick at ZeldaMouse and gives the game the real mouse. Close the emulator first.
   .\Set-Config.ps1 -UserFolder "D:\Fritchii\user"     (a backup is written next to qt-config.ini)
   Undo: put the backup back. #>
param([Parameter(Mandatory)][string]$UserFolder)
$ErrorActionPreference = 'Stop'
if (Get-Process fritchii, lichii, eden -ErrorAction SilentlyContinue) { throw 'Close the emulator first: it rewrites its settings when it exits.' }
$file = Join-Path $UserFolder 'config\qt-config.ini'
$enc = [Text.Encoding]::GetEncoding(28591)   # keeps every byte
$text = $enc.GetString([IO.File]::ReadAllBytes($file))
$want = [ordered]@{
    'mouse_enabled'   = 'true'
    'player_0_rstick' = '"engine:cemuhookudp,guid:0000000000000000000000007f000001,port:26760,pad:0,axis_x:2,axis_y:3,range:1.000000,deadzone:0.000000,threshold:0.500000"'
}
foreach ($k in $want.Keys) {
    foreach ($pair in @(@("(?m)^$k\\default=[^\r\n]*", "$k\default=false"), @("(?m)^$k=[^\r\n]*", "$k=$($want[$k])"))) {
        if ([regex]::Matches($text, $pair[0]).Count -ne 1) { throw "Expected one '$k' in qt-config.ini. Start the emulator once, close it, and try again." }
        $text = [regex]::Replace($text, $pair[0], $pair[1].Replace('$', '$$'))
    }
}
Copy-Item -LiteralPath $file "$file.bak-$(Get-Date -Format yyyyMMdd-HHmmss)"
[IO.File]::WriteAllBytes($file, $enc.GetBytes($text))
'Done. Now tick MouseCamera-Native in the game''s Add-Ons.'
