# Essai réel : joue Win+Maj+S, trace flèche, rectangle, ligne et numéros, puis vérifie le PNG et le presse-papiers.
# Ne touchez ni à la souris ni au clavier pendant 5 secondes. fleche.exe doit tourner.
param([int]$Screen = 0, [string]$OverlayShot)
$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Windows.Forms, System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Runtime.InteropServices; using System.Threading; using System.Windows.Forms;
public static class Robot {
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
  [DllImport("user32.dll")] static extern void keybd_event(byte k, byte s, uint f, UIntPtr e);
  [DllImport("user32.dll")] static extern void mouse_event(uint f, int x, int y, uint d, UIntPtr e);
  [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
  public static void Wait(int ms) { for (int i = 0; i < ms; i += 10) { Application.DoEvents(); Thread.Sleep(10); } }
  public static void Keys(params byte[] keys) {
    foreach (byte k in keys) { keybd_event(k, 0, 0, UIntPtr.Zero); Wait(20); }
    Array.Reverse(keys);
    foreach (byte k in keys) { keybd_event(k, 0, 2, UIntPtr.Zero); Wait(20); }
    Wait(150);
  }
  public static void Drag(int x1, int y1, int x2, int y2) {
    SetCursorPos(x1, y1); Wait(40); mouse_event(2, 0, 0, 0, UIntPtr.Zero); Wait(40);
    SetCursorPos((x1 + x2) / 2, (y1 + y2) / 2); Wait(40); SetCursorPos(x2, y2); Wait(40);
    mouse_event(4, 0, 0, 0, UIntPtr.Zero); Wait(150);
  }
}
'@
[void][Robot]::SetProcessDpiAwarenessContext([IntPtr]-4)
function Assert($ok, $what) { if (-not $ok) { throw "ECHEC : $what" }; "ok  $what" }

$folder = (New-Object -ComObject Shell.Application).NameSpace('shell:Screenshots').Self.Path
$start = Get-Date
$screens = @([Windows.Forms.Screen]::AllScreens | Sort-Object Primary -Descending)
$page = New-Object Windows.Forms.Form -Property @{ FormBorderStyle = 'None'; StartPosition = 'Manual'; TopMost = $true; BackColor = 'White'; ShowInTaskbar = $false }
$page.Bounds = $screens[$Screen].Bounds
$web = New-Object Windows.Forms.Label -Property @{ Dock = 'Fill'; TextAlign = 'MiddleCenter'; Text = 'Bonjour'; Font = (New-Object Drawing.Font 'Segoe UI', 60); BackColor = 'AliceBlue' }
$page.Controls.Add($web)
$x = $page.Left + 300; $y = $page.Top + 200
try {
  $page.Show(); [Robot]::Wait(300)
  [Robot]::Keys(0x5B, 0x10, 0x53)                                  # Win+Maj+S
  [Robot]::Wait(300)
  [Robot]::Drag($x, $y, ($x + 900), ($y + 500))                    # zone
  [Robot]::Drag(($x + 100), ($y + 420), ($x + 300), ($y + 300))    # fleche, par defaut
  [Robot]::Keys(0x52); [Robot]::Drag(($x + 250), ($y + 170), ($x + 650), ($y + 330))
  [Robot]::Keys(0x4C); [Robot]::Drag(($x + 250), ($y + 400), ($x + 650), ($y + 400))
  [Robot]::Drag(($x + 20), ($y + 20), ($x + 200), ($y + 20)); [Robot]::Keys(0x11, 0x5A)  # ligne puis Ctrl+Z
  [Robot]::Keys(0x4E); foreach ($n in 1..3) { [Robot]::Drag(($x + 700 + 50 * $n), ($y + 60), ($x + 700 + 50 * $n), ($y + 60)) }
  [Robot]::Keys(0x11, 0x5A)                                        # numeros 1 et 2, le 3 annule
  if ($OverlayShot) {
    $b = New-Object Drawing.Bitmap 1100, 740
    $g = [Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(($x - 100), ($y - 100), 0, 0, $b.Size); $b.Save($OverlayShot)
  }
  [Robot]::Keys(0x0D); [Robot]::Wait(500)                          # Entree
  [Robot]::Keys(0x5B, 0x10, 0x53); [Robot]::Wait(300)
  [Robot]::Drag($x, $y, ($x + 300), ($y + 200)); [Robot]::Keys(0x1B)  # Echap : rien de plus
} finally { $page.Close() }

$files = @(Get-ChildItem $folder -Filter *.png | Where-Object { $_.CreationTime -ge $start })
Assert ($files.Count -eq 1) 'un seul PNG enregistre'
$png = New-Object Drawing.Bitmap $files[0].FullName
Assert ($png.Width -eq 900 -and $png.Height -eq 500) 'taille exacte de la zone'
function IsRed($px, $py) { $c = $png.GetPixel($px, $py); $c.R -gt 200 -and $c.G -lt 90 }
Assert (IsRed 200 360) 'fleche'
Assert (IsRed 450 170) 'rectangle'
Assert (IsRed 450 400) 'ligne'
Assert (-not (IsRed 100 20)) 'Ctrl+Z'
Assert ((IsRed 738 60) -and (IsRed 788 60) -and -not (IsRed 838 60)) 'numeros'
$differ = 0; foreach ($i in -8..8) { foreach ($j in -8..8) { if ($png.GetPixel((750 + $i), (60 + $j)) -ne $png.GetPixel((800 + $i), (60 + $j))) { $differ++ } } }
Assert ($differ -gt 20) 'le 2 suit le 1'
Assert (-not (Get-Process SnippingTool, ScreenClippingHost -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $start })) "l'outil de Windows ne s'ouvre pas"
$png.Dispose()
$clip = [Windows.Forms.Clipboard]::GetImage()
Assert ($clip -and $clip.Width -eq 900 -and $clip.Height -eq 500) 'image dans le presse-papiers'
Remove-Item $files[0].FullName
'Tout est bon.'
