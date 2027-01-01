# Convert the approved artwork once at build time to ViceHook's texture format.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$im=[Drawing.Image]::FromFile((Join-Path $PSScriptRoot 'menu-photo.png'))
$format=[Drawing.Imaging.PixelFormat]::Format32bppPArgb
$out=[Drawing.Bitmap]::new(864,320,$format)
try {
 $g=[Drawing.Graphics]::FromImage($out)
 try {
  $g.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
  $g.PixelOffsetMode=[Drawing.Drawing2D.PixelOffsetMode]::HighQuality
  $g.DrawImage($im,0,0,864,320)
 } finally { $g.Dispose() }
 $bits=$out.LockBits([Drawing.Rectangle]::new(0,0,864,320),[Drawing.Imaging.ImageLockMode]::ReadOnly,$format)
 try {
  $pixels=New-Object byte[] (864*320*4)
  [Runtime.InteropServices.Marshal]::Copy($bits.Scan0,$pixels,0,$pixels.Length)
  [IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'menu-banner.bgra'),$pixels)
 } finally { $out.UnlockBits($bits) }
} finally { $out.Dispose(); $im.Dispose() }
