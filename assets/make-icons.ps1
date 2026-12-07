param(
    [string]$OutDir = (Join-Path $PSScriptRoot 'icons')
)
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = 'Stop'

if (-not (Test-Path $OutDir)) {
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
}

function New-RoundedPath([double]$x, [double]$y, [double]$w, [double]$h, [double]$r) {
    $p = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $d = $r * 2
    if ($d -le 0.1) {
        $p.AddRectangle([System.Drawing.RectangleF]::new([float]$x, [float]$y, [float]$w, [float]$h))
        return $p
    }
    $p.AddArc([float]$x, [float]$y, [float]$d, [float]$d, 180, 90)
    $p.AddArc([float]($x + $w - $d), [float]$y, [float]$d, [float]$d, 270, 90)
    $p.AddArc([float]($x + $w - $d), [float]($y + $h - $d), [float]$d, [float]$d, 0, 90)
    $p.AddArc([float]$x, [float]($y + $h - $d), [float]$d, [float]$d, 90, 90)
    $p.CloseFigure()
    return $p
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

function Save-CustomIco([string]$Path, [scriptblock]$DrawFn, [int[]]$Sizes = @(16, 20, 24, 32, 48, 64)) {
    $images = @()
    foreach ($s in $Sizes) {
        $bmp = [System.Drawing.Bitmap]::new($s, $s, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $g.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
        $g.Clear([System.Drawing.Color]::Transparent)

        $k = $s / 64.0
        & $DrawFn $g $k
        $g.Dispose()

        $bytes = Get-IconDib $bmp
        $images += ,@{ Size = $s; Bytes = [byte[]]$bytes }
        $bmp.Dispose()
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

function New-WhitePen([double]$k, [double]$w = 4.5) {
    $pen = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(255, 250, 250, 255), [float]([math]::Max(1.35, $w * $k)))
    $pen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $pen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $pen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
    return $pen
}

function New-WhiteBrush() {
    return [System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(255, 250, 250, 255))
}

$icons = @{
    'monitor' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.4
        $p = New-RoundedPath (7 * $k) (11 * $k) (50 * $k) (34 * $k) (5 * $k)
        $g.DrawPath($pen, $p); $p.Dispose()
        $g.DrawLine($pen, [float](32 * $k), [float](45 * $k), [float](32 * $k), [float](53 * $k))
        $g.DrawLine($pen, [float](20 * $k), [float](54 * $k), [float](44 * $k), [float](54 * $k))
        $pen.Dispose()
    }
    'monitor-off' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.4
        $p = New-RoundedPath (7 * $k) (11 * $k) (50 * $k) (34 * $k) (5 * $k)
        $g.DrawPath($pen, $p); $p.Dispose()
        $g.DrawLine($pen, [float](20 * $k), [float](54 * $k), [float](44 * $k), [float](54 * $k))
        $g.DrawLine($pen, [float](13 * $k), [float](48 * $k), [float](51 * $k), [float](8 * $k))
        $pen.Dispose()
    }
    'resolution' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.2
        $p = New-RoundedPath (7 * $k) (11 * $k) (50 * $k) (34 * $k) (5 * $k)
        $g.DrawPath($pen, $p); $p.Dispose()
        $g.DrawLine($pen, [float](20 * $k), [float](54 * $k), [float](44 * $k), [float](54 * $k))
        # Inner diagonal expand arrows
        $g.DrawLine($pen, [float](22 * $k), [float](35 * $k), [float](42 * $k), [float](21 * $k))
        $g.DrawLine($pen, [float](34 * $k), [float](21 * $k), [float](42 * $k), [float](21 * $k))
        $g.DrawLine($pen, [float](42 * $k), [float](21 * $k), [float](42 * $k), [float](29 * $k))
        $g.DrawLine($pen, [float](22 * $k), [float](27 * $k), [float](22 * $k), [float](35 * $k))
        $g.DrawLine($pen, [float](22 * $k), [float](35 * $k), [float](30 * $k), [float](35 * $k))
        $pen.Dispose()
    }
    'bolt' = {
        param($g, $k)
        $brush = New-WhiteBrush
        $pts = [System.Drawing.PointF[]]@(
            [System.Drawing.PointF]::new([float](36 * $k), [float](6 * $k)),
            [System.Drawing.PointF]::new([float](14 * $k), [float](35 * $k)),
            [System.Drawing.PointF]::new([float](30 * $k), [float](35 * $k)),
            [System.Drawing.PointF]::new([float](27 * $k), [float](58 * $k)),
            [System.Drawing.PointF]::new([float](50 * $k), [float](28 * $k)),
            [System.Drawing.PointF]::new([float](34 * $k), [float](28 * $k))
        )
        $g.FillPolygon($brush, $pts)
        $brush.Dispose()
    }
    'power' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.8
        $g.DrawArc($pen, [float](12 * $k), [float](14 * $k), [float](40 * $k), [float](40 * $k), -52, 284)
        $g.DrawLine($pen, [float](32 * $k), [float](8 * $k), [float](32 * $k), [float](28 * $k))
        $pen.Dispose()
    }
    'console' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.2
        $p = New-RoundedPath (8 * $k) (18 * $k) (48 * $k) (28 * $k) (12 * $k)
        $g.DrawPath($pen, $p); $p.Dispose()
        # D-pad
        $g.DrawLine($pen, [float](21 * $k), [float](26 * $k), [float](21 * $k), [float](38 * $k))
        $g.DrawLine($pen, [float](15 * $k), [float](32 * $k), [float](27 * $k), [float](32 * $k))
        $pen.Dispose()
        # Buttons
        $b = New-WhiteBrush
        $g.FillEllipse($b, [float](41 * $k), [float](25 * $k), [float](6 * $k), [float](6 * $k))
        $g.FillEllipse($b, [float](35 * $k), [float](33 * $k), [float](6 * $k), [float](6 * $k))
        $b.Dispose()
    }
    'aspect' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.5
        # Top-left corner
        $g.DrawLine($pen, [float](10 * $k), [float](24 * $k), [float](10 * $k), [float](14 * $k))
        $g.DrawLine($pen, [float](10 * $k), [float](14 * $k), [float](22 * $k), [float](14 * $k))
        # Top-right corner
        $g.DrawLine($pen, [float](42 * $k), [float](14 * $k), [float](54 * $k), [float](14 * $k))
        $g.DrawLine($pen, [float](54 * $k), [float](14 * $k), [float](54 * $k), [float](24 * $k))
        # Bottom-left corner
        $g.DrawLine($pen, [float](10 * $k), [float](40 * $k), [float](10 * $k), [float](50 * $k))
        $g.DrawLine($pen, [float](10 * $k), [float](50 * $k), [float](22 * $k), [float](50 * $k))
        # Bottom-right corner
        $g.DrawLine($pen, [float](42 * $k), [float](50 * $k), [float](54 * $k), [float](50 * $k))
        $g.DrawLine($pen, [float](54 * $k), [float](50 * $k), [float](54 * $k), [float](40 * $k))
        # Inner box
        $p = New-RoundedPath (21 * $k) (24 * $k) (22 * $k) (16 * $k) (3 * $k)
        $g.DrawPath($pen, $p); $p.Dispose()
        $pen.Dispose()
    }
    'refresh' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.6
        $g.DrawArc($pen, [float](12 * $k), [float](12 * $k), [float](40 * $k), [float](40 * $k), 25, 290)
        $g.DrawLine($pen, [float](41 * $k), [float](13 * $k), [float](50 * $k), [float](19 * $k))
        $g.DrawLine($pen, [float](50 * $k), [float](19 * $k), [float](49 * $k), [float](9 * $k))
        $pen.Dispose()
    }
    'sliders' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.2
        $g.DrawLine($pen, [float](10 * $k), [float](16 * $k), [float](54 * $k), [float](16 * $k))
        $g.DrawLine($pen, [float](10 * $k), [float](32 * $k), [float](54 * $k), [float](32 * $k))
        $g.DrawLine($pen, [float](10 * $k), [float](48 * $k), [float](54 * $k), [float](48 * $k))
        $pen.Dispose()
        $b = New-WhiteBrush
        $g.FillEllipse($b, [float](18 * $k), [float](11 * $k), [float](10 * $k), [float](10 * $k))
        $g.FillEllipse($b, [float](37 * $k), [float](27 * $k), [float](10 * $k), [float](10 * $k))
        $g.FillEllipse($b, [float](22 * $k), [float](43 * $k), [float](10 * $k), [float](10 * $k))
        $b.Dispose()
    }
    'grid' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.2
        $p1 = New-RoundedPath (10 * $k) (10 * $k) (18 * $k) (18 * $k) (4 * $k)
        $p2 = New-RoundedPath (36 * $k) (10 * $k) (18 * $k) (18 * $k) (4 * $k)
        $p3 = New-RoundedPath (10 * $k) (36 * $k) (18 * $k) (18 * $k) (4 * $k)
        $p4 = New-RoundedPath (36 * $k) (36 * $k) (18 * $k) (18 * $k) (4 * $k)
        $g.DrawPath($pen, $p1); $g.DrawPath($pen, $p2)
        $g.DrawPath($pen, $p3); $g.DrawPath($pen, $p4)
        $p1.Dispose(); $p2.Dispose(); $p3.Dispose(); $p4.Dispose()
        $pen.Dispose()
    }
    'star' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.2
        $pts = New-Object System.Collections.Generic.List[System.Drawing.PointF]
        for ($i = 0; $i -lt 10; $i++) {
            $ang = -90 + $i * 36
            $rad = $ang * [math]::PI / 180.0
            $r = if ($i % 2 -eq 0) { 24 * $k } else { 10.5 * $k }
            $pts.Add([System.Drawing.PointF]::new([float](32 * $k + [math]::Cos($rad) * $r), [float](33 * $k + [math]::Sin($rad) * $r)))
        }
        $g.DrawPolygon($pen, $pts.ToArray())
        $pen.Dispose()
    }
    'layers' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.0
        $top = [System.Drawing.PointF[]]@(
            [System.Drawing.PointF]::new([float](32 * $k), [float](10 * $k)),
            [System.Drawing.PointF]::new([float](54 * $k), [float](22 * $k)),
            [System.Drawing.PointF]::new([float](32 * $k), [float](34 * $k)),
            [System.Drawing.PointF]::new([float](10 * $k), [float](22 * $k))
        )
        $g.DrawPolygon($pen, $top)
        $g.DrawLine($pen, [float](10 * $k), [float](33 * $k), [float](32 * $k), [float](45 * $k))
        $g.DrawLine($pen, [float](32 * $k), [float](45 * $k), [float](54 * $k), [float](33 * $k))
        $g.DrawLine($pen, [float](10 * $k), [float](43 * $k), [float](32 * $k), [float](55 * $k))
        $g.DrawLine($pen, [float](32 * $k), [float](55 * $k), [float](54 * $k), [float](43 * $k))
        $pen.Dispose()
    }
    'eye' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.2
        $p = [System.Drawing.Drawing2D.GraphicsPath]::new()
        $p.AddBezier([float](8 * $k), [float](32 * $k), [float](20 * $k), [float](15 * $k), [float](44 * $k), [float](15 * $k), [float](56 * $k), [float](32 * $k))
        $p.AddBezier([float](56 * $k), [float](32 * $k), [float](44 * $k), [float](49 * $k), [float](20 * $k), [float](49 * $k), [float](8 * $k), [float](32 * $k))
        $g.DrawPath($pen, $p); $p.Dispose()
        $g.DrawEllipse($pen, [float](25 * $k), [float](25 * $k), [float](14 * $k), [float](14 * $k))
        $pen.Dispose()
    }
    'terminal' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.2
        $p = New-RoundedPath (8 * $k) (12 * $k) (48 * $k) (40 * $k) (6 * $k)
        $g.DrawPath($pen, $p); $p.Dispose()
        $g.DrawLine($pen, [float](19 * $k), [float](25 * $k), [float](28 * $k), [float](32 * $k))
        $g.DrawLine($pen, [float](28 * $k), [float](32 * $k), [float](19 * $k), [float](39 * $k))
        $g.DrawLine($pen, [float](32 * $k), [float](40 * $k), [float](45 * $k), [float](40 * $k))
        $pen.Dispose()
    }
    'spark' = {
        param($g, $k)
        $b = New-WhiteBrush
        $pts = [System.Drawing.PointF[]]@(
            [System.Drawing.PointF]::new([float](32 * $k), [float](6 * $k)),
            [System.Drawing.PointF]::new([float](38 * $k), [float](26 * $k)),
            [System.Drawing.PointF]::new([float](58 * $k), [float](32 * $k)),
            [System.Drawing.PointF]::new([float](38 * $k), [float](38 * $k)),
            [System.Drawing.PointF]::new([float](32 * $k), [float](58 * $k)),
            [System.Drawing.PointF]::new([float](26 * $k), [float](38 * $k)),
            [System.Drawing.PointF]::new([float](6 * $k), [float](32 * $k)),
            [System.Drawing.PointF]::new([float](26 * $k), [float](26 * $k))
        )
        $g.FillPolygon($b, $pts)
        $b.Dispose()
    }
    'shield' = {
        param($g, $k)
        $pen = New-WhitePen $k 4.2
        $p = [System.Drawing.Drawing2D.GraphicsPath]::new()
        $p.AddLine([float](32 * $k), [float](8 * $k), [float](51 * $k), [float](16 * $k))
        $p.AddLine([float](51 * $k), [float](16 * $k), [float](51 * $k), [float](31 * $k))
        $p.AddBezier([float](51 * $k), [float](31 * $k), [float](51 * $k), [float](44 * $k), [float](40 * $k), [float](52 * $k), [float](32 * $k), [float](56 * $k))
        $p.AddBezier([float](32 * $k), [float](56 * $k), [float](24 * $k), [float](52 * $k), [float](13 * $k), [float](44 * $k), [float](13 * $k), [float](31 * $k))
        $p.AddLine([float](13 * $k), [float](31 * $k), [float](13 * $k), [float](16 * $k))
        $p.CloseFigure()
        $g.DrawPath($pen, $p); $p.Dispose()
        $pen.Dispose()
    }
}

foreach ($name in ($icons.Keys | Sort-Object)) {
    $path = Join-Path $OutDir ($name + '.ico')
    Save-CustomIco $path $icons[$name]
    Write-Output "Wrote $path"
}
