<# Points Player 1's right stick at ZeldaMouse and gives the game the real mouse. Close the emulator first.
   .\Set-Config.ps1 -UserFolder "D:\Fritchii\user"     (a backup is written next to qt-config.ini)
   -Buttons also binds A, X, Y and + to the helper (Space and left click then continue conversations, Esc opens the menu),
   B to the forward side button, the left stick click to H, and takes Esc away from "Exit Fullscreen" (F11 still works).
   Undo: put the backup back. #>
param([Parameter(Mandatory)][string]$UserFolder, [switch]$Buttons)
$ErrorActionPreference = 'Stop'
if (Get-Process fritchii, lichii, eden -ErrorAction SilentlyContinue) { throw 'Close the emulator first: it rewrites its settings when it exits.' }
$file = Join-Path $UserFolder 'config\qt-config.ini'
$enc = [Text.Encoding]::GetEncoding(28591)   # keeps every byte
$text = $enc.GetString([IO.File]::ReadAllBytes($file))
$want = [ordered]@{
    'mouse_enabled'   = 'true'
    'player_0_rstick' = '"engine:cemuhookudp,guid:0000000000000000000000007f000001,port:26760,pad:0,axis_x:2,axis_y:3,range:1.000000,deadzone:0.000000,threshold:0.500000"'
}
if ($Buttons) {
    $pad = '"engine:cemuhookudp,guid:0000000000000000000000007f000001,port:26760,pad:0,button:{0}"'
    $want['player_0_button_a'] = $pad -f 0x2000
    $want['player_0_button_x'] = $pad -f 0x1000
    $want['player_0_button_y'] = $pad -f 0x8000
    $want['player_0_button_plus'] = $pad -f 8
    $want['player_0_button_b'] = '"engine:mouse,button:4"'
    $want['player_0_button_lstick'] = '"engine:keyboard,code:72,toggle:0"'
    $esc = '(?m)^(Shortcuts\\Main%20Window\\Exit%20Fullscreen\\KeySeq)(\\default)?=[^\r\n]*'
    $text = [regex]::Replace($text, $esc, { param($m) $m.Groups[1].Value + $(if ($m.Groups[2].Success) { '\default=false' } else { '=' }) })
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
