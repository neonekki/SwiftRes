param(
    [string]$OutDir = $PSScriptRoot
)
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = 'Stop'

function New-RoundedPath([double]$x, [double]$y, [double]$w, [double]$h, [double]$r) {
    $p = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $d = $r * 2
    $p.AddArc([float]$x, [float]$y, [float]$d, [float]$d, 180, 90)
    $p.AddArc([float]($x + $w - $d), [float]$y, [float]$d, [float]$d, 270, 90)
    $p.AddArc([float]($x + $w - $d), [float]($y + $h - $d), [float]$d, [float]$d, 0, 90)
    $p.AddArc([float]$x, [float]($y + $h - $d), [float]$d, [float]$d, 90, 90)
    $p.CloseFigure()
    return $p
}

function New-IconBitmap([int]$Size) {
    $bmp = [System.Drawing.Bitmap]::new($Size, $Size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
    $g.Clear([System.Drawing.Color]::Transparent)

    $k = $Size / 1024.0

    # Rounded-square tile
    $bgPath = New-RoundedPath (32 * $k) (32 * $k) (960 * $k) (960 * $k) (212 * $k)
    $bgRect = [System.Drawing.RectangleF]::new([float](32 * $k), [float](32 * $k), [float](960 * $k), [float](960 * $k))
    $bgBrush = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
        $bgRect,
        [System.Drawing.Color]::FromArgb(255, 24, 24, 33),
        [System.Drawing.Color]::FromArgb(255, 5, 5, 9),
        [System.Drawing.Drawing2D.LinearGradientMode]::Vertical)
    $g.FillPath($bgBrush, $bgPath)
    $bgBrush.Dispose()

    $edgePen = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(255, 46, 46, 62), [float](7 * $k))
    $edgePen.Alignment = [System.Drawing.Drawing2D.PenAlignment]::Inset
    $g.DrawPath($edgePen, $bgPath)
    $edgePen.Dispose()
    $bgPath.Dispose()

    # Monitor frame
    $framePath = New-RoundedPath (150 * $k) (214 * $k) (724 * $k) (476 * $k) (72 * $k)
    $frameRect = [System.Drawing.RectangleF]::new([float](150 * $k), [float](214 * $k), [float](724 * $k), [float](476 * $k))
    $frameBrush = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
        $frameRect,
        [System.Drawing.Color]::FromArgb(255, 250, 250, 255),
        [System.Drawing.Color]::FromArgb(255, 200, 200, 218),
        [System.Drawing.Drawing2D.LinearGradientMode]::Vertical)
    $g.FillPath($frameBrush, $framePath)
    $frameBrush.Dispose()
    $framePath.Dispose()

    # Screen
    $scrPath = New-RoundedPath (214 * $k) (278 * $k) (596 * $k) (348 * $k) (40 * $k)
    $scrRect = [System.Drawing.RectangleF]::new([float](214 * $k), [float](278 * $k), [float](596 * $k), [float](348 * $k))
    $scrBrush = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
        $scrRect,
        [System.Drawing.Color]::FromArgb(255, 12, 24, 40),
        [System.Drawing.Color]::FromArgb(255, 3, 4, 7),
        [System.Drawing.Drawing2D.LinearGradientMode]::Vertical)
    $g.FillPath($scrBrush, $scrPath)
    $scrBrush.Dispose()

    $glowPen = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(80, 56, 189, 248), [float](10 * $k))
    $g.DrawPath($glowPen, $scrPath)
    $glowPen.Dispose()
    $scrPath.Dispose()

    # Stand
    $standBrush = [System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(255, 222, 222, 234))
    $neckPath = New-RoundedPath (478 * $k) (686 * $k) (68 * $k) (66 * $k) (12 * $k)
    $g.FillPath($standBrush, $neckPath)
    $neckPath.Dispose()
    $basePath = New-RoundedPath (362 * $k) (752 * $k) (300 * $k) (58 * $k) (29 * $k)
    $g.FillPath($standBrush, $basePath)
    $basePath.Dispose()
    $standBrush.Dispose()

    # Bolt
    $pts = [System.Drawing.PointF[]]@(
        [System.Drawing.PointF]::new([float](550 * $k), [float](322 * $k)),
        [System.Drawing.PointF]::new([float](400 * $k), [float](479 * $k)),
        [System.Drawing.PointF]::new([float](500 * $k), [float](479 * $k)),
        [System.Drawing.PointF]::new([float](482 * $k), [float](608 * $k)),
        [System.Drawing.PointF]::new([float](650 * $k), [float](436 * $k)),
        [System.Drawing.PointF]::new([float](550 * $k), [float](436 * $k))
    )
    $bolt = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $bolt.AddPolygon($pts)
    $bolt.CloseFigure()

    $boltRect = [System.Drawing.RectangleF]::new([float](400 * $k), [float](322 * $k), [float](250 * $k), [float](286 * $k))
    $boltBrush = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
        $boltRect,
        [System.Drawing.Color]::FromArgb(255, 224, 242, 254),
        [System.Drawing.Color]::FromArgb(255, 14, 165, 233),
        [System.Drawing.Drawing2D.LinearGradientMode]::Vertical)
    $g.FillPath($boltBrush, $bolt)
    $boltBrush.Dispose()
    $bolt.Dispose()

    $g.Dispose()
    return $bmp
}

function Get-IconDib([System.Drawing.Bitmap]$Bitmap) {
    $w = $Bitmap.Width; $h = $Bitmap.Height
    $rect = [System.Drawing.Rectangle]::new(0, 0, $w, $h)
    $data = $Bitmap.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::ReadOnly, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $stride = $data.Stride
    $raw = [byte[]]::new($stride * $h)
    [System.Runtime.InteropServices.Marshal]::Copy($data.Scan0, $raw, 0, $raw.Length)
    $Bitmap.UnlockBits($data)

    $maskStride = [int]([math]::Ceiling($w / 32.0) * 4)
    $mask = [byte[]]::new($maskStride * $h)

    $ms = [System.IO.MemoryStream]::new()
    $bw = [System.IO.BinaryWriter]::new($ms)
    $bw.Write([uint32]40)
    $bw.Write([int32]$w)
    $bw.Write([int32]($h * 2))
    $bw.Write([uint16]1)
    $bw.Write([uint16]32)
    $bw.Write([uint32]0)
    $bw.Write([uint32]($w * $h * 4))
    $bw.Write([int32]0); $bw.Write([int32]0)
    $bw.Write([uint32]0); $bw.Write([uint32]0)
    for ($y = $h - 1; $y -ge 0; $y--) {
        $bw.Write($raw, $y * $stride, $w * 4)
    }
    $bw.Write($mask)
    $bw.Dispose()
    return ,$ms.ToArray()
}

function Save-Ico([string]$Path, [int[]]$Sizes) {
    $images = @()
    foreach ($s in $Sizes) {
        $b = New-IconBitmap $s
        if ($s -ge 256) {
            $ms = [System.IO.MemoryStream]::new()
            $b.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
            $images += ,@{ Size = $s; Bytes = $ms.ToArray() }
            $ms.Dispose()
        } else {
            $bytes = Get-IconDib $b
            $images += ,@{ Size = $s; Bytes = [byte[]]$bytes }
        }
        $b.Dispose()
    }
    $fs = [System.IO.File]::Create($Path)
    $bw = [System.IO.BinaryWriter]::new($fs)
    $bw.Write([uint16]0); $bw.Write([uint16]1); $bw.Write([uint16]$images.Count)
    $offset = 6 + (16 * $images.Count)
    foreach ($img in $images) {
        $s = $img.Size
        $dim = if ($s -ge 256) { 0 } else { $s }
        $bw.Write([byte]$dim); $bw.Write([byte]$dim)
        $bw.Write([byte]0); $bw.Write([byte]0)
        $bw.Write([uint16]1); $bw.Write([uint16]32)
        $bw.Write([uint32]$img.Bytes.Length); $bw.Write([uint32]$offset)
        $offset += $img.Bytes.Length
    }
    foreach ($img in $images) { $bw.Write($img.Bytes) }
    $bw.Dispose(); $fs.Dispose()
}

$ico = Join-Path $OutDir 'icon.ico'
$png = Join-Path $OutDir 'icon.png'
$master = New-IconBitmap 1024
$master.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
$master.Dispose()
Save-Ico $ico @(16, 20, 24, 32, 40, 48, 64, 128, 256)
Write-Output "Wrote $ico"
Write-Output "Wrote $png"
