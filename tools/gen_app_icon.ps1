param(
    [string]$OutIco = (Join-Path $PSScriptRoot "..\src\app.ico"),
    [string]$PreviewPng = "",
    [string]$OutPng128 = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

Add-Type -AssemblyName System.Drawing

function Render-ClockBitmap {
    param([int]$Size)

    $bmp = New-Object System.Drawing.Bitmap($Size, $Size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.Clear([System.Drawing.Color]::Transparent)

    $pad = if ($Size -le 20) { 0.8 } elseif ($Size -le 32) { 1.2 } else { $Size * 0.05 }
    $ringW = if ($Size -le 20) { 1.4 } elseif ($Size -le 32) { 1.9 } else { [Math]::Max(2.2, $Size * 0.068) }
    $dialRect = New-Object System.Drawing.RectangleF(
        [float]($pad + $ringW * 0.5),
        [float]($pad + $ringW * 0.5),
        [float]($Size - 2 * $pad - $ringW),
        [float]($Size - 2 * $pad - $ringW)
    )

    $grad = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
        $dialRect,
        [System.Drawing.Color]::FromArgb(255, 28, 36, 44),
        [System.Drawing.Color]::FromArgb(255, 38, 51, 62),
        [System.Drawing.Drawing2D.LinearGradientMode]::Vertical
    )
    $g.FillEllipse($grad, $dialRect)
    $grad.Dispose()

    $ringPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 72, 190, 240), [float]$ringW)
    $g.DrawEllipse($ringPen, $dialRect)
    $ringPen.Dispose()

    $cx = $Size * 0.5
    $cy = $Size * 0.5
    $radius = ($dialRect.Width) * 0.5

    if ($Size -ge 24) {
        $tickW = [Math]::Max(1.0, $Size * 0.042)
        $tickPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(175, 165, 190, 210), [float]$tickW)
        $tickPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
        $tickPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
        $rOuter = $radius * 0.82
        $rInner = $radius * 0.68
        foreach ($deg in @(0, 90, 180, 270)) {
            $rad = $deg * [Math]::PI / 180.0
            $x1 = [float]($cx + $rInner * [Math]::Sin($rad))
            $y1 = [float]($cy - $rInner * [Math]::Cos($rad))
            $x2 = [float]($cx + $rOuter * [Math]::Sin($rad))
            $y2 = [float]($cy - $rOuter * [Math]::Cos($rad))
            $g.DrawLine($tickPen, $x1, $y1, $x2, $y2)
        }
        $tickPen.Dispose()
    }

    if ($Size -ge 32) {
        # Warm accent dot at 8 o'clock (240 deg clockwise from 12 o'clock) for GMT+8 motif
        $rad8 = 240.0 * [Math]::PI / 180.0
        $rDot = $radius * 0.74
        $dotR = [Math]::Max(1.3, $Size * 0.045)
        $dx = [float]($cx + $rDot * [Math]::Sin($rad8) - $dotR)
        $dy = [float]($cy - $rDot * [Math]::Cos($rad8) - $dotR)
        $warmBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 255, 170, 90))
        $g.FillEllipse($warmBrush, $dx, $dy, [float](2 * $dotR), [float](2 * $dotR))
        $warmBrush.Dispose()
    }

    # Minute hand pointing to 12 o'clock (0 deg)
    $minW = if ($Size -le 20) { 1.5 } elseif ($Size -le 32) { 2.0 } else { [Math]::Max(2.2, $Size * 0.072) }
    $minLen = $radius * 0.62
    $handPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 248, 250, 252), [float]$minW)
    $handPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $handPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $g.DrawLine($handPen, [float]$cx, [float]$cy, [float]$cx, [float]($cy - $minLen))
    $handPen.Dispose()

    # Hour hand pointing to 8 o'clock (240 deg)
    $hrW = if ($Size -le 20) { 1.8 } elseif ($Size -le 32) { 2.4 } else { [Math]::Max(2.6, $Size * 0.088) }
    $hrLen = $radius * 0.44
    $radHr = 240.0 * [Math]::PI / 180.0
    $hrPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 255, 255, 255), [float]$hrW)
    $hrPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $hrPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $g.DrawLine($hrPen, [float]$cx, [float]$cy, [float]($cx + $hrLen * [Math]::Sin($radHr)), [float]($cy - $hrLen * [Math]::Cos($radHr)))
    $hrPen.Dispose()

    # Sky-cyan center pivot dot
    $pivR = if ($Size -le 20) { 1.3 } elseif ($Size -le 32) { 1.8 } else { [Math]::Max(2.0, $Size * 0.068) }
    $pivBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 72, 190, 240))
    $g.FillEllipse($pivBrush, [float]($cx - $pivR), [float]($cy - $pivR), [float](2 * $pivR), [float](2 * $pivR))
    $pivBrush.Dispose()

    $g.Dispose()
    return $bmp
}

function Convert-BitmapToDibPayload {
    param([System.Drawing.Bitmap]$Bmp)
    $w = $Bmp.Width
    $h = $Bmp.Height

    $ms = New-Object System.IO.MemoryStream
    $bw = New-Object System.IO.BinaryWriter($ms)

    # BITMAPINFOHEADER (40 bytes)
    $bw.Write([uint32]40)
    $bw.Write([int32]$w)
    $bw.Write([int32]($h * 2)) # XOR + AND
    $bw.Write([uint16]1)
    $bw.Write([uint16]32)
    $bw.Write([uint32]0) # BI_RGB
    $xorBytes = $w * $h * 4
    $andStride = [int](([Math]::Floor(($w + 31) / 32)) * 4)
    $andBytes = $andStride * $h
    $bw.Write([uint32]($xorBytes + $andBytes))
    $bw.Write([int32]0)
    $bw.Write([int32]0)
    $bw.Write([uint32]0)
    $bw.Write([uint32]0)

    $rect = New-Object System.Drawing.Rectangle(0, 0, $w, $h)
    $data = $Bmp.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::ReadOnly, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $raw = New-Object byte[] ($w * $h * 4)
    [System.Runtime.InteropServices.Marshal]::Copy($data.Scan0, $raw, 0, $raw.Length)
    $Bmp.UnlockBits($data)

    # Write bottom-up BGRA rows
    $rowBytes = $w * 4
    for ($y = $h - 1; $y -ge 0; $y--) {
        $bw.Write($raw, $y * $rowBytes, $rowBytes)
    }

    # Zeroed 1bpp AND mask (32-bit alpha handles transparency)
    $zeros = New-Object byte[] $andBytes
    $bw.Write($zeros)

    $bw.Flush()
    $bytes = $ms.ToArray()
    $bw.Dispose()
    $ms.Dispose()
    return ,$bytes
}

function Convert-BitmapToPngPayload {
    param([System.Drawing.Bitmap]$Bmp)
    $ms = New-Object System.IO.MemoryStream
    $Bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $bytes = $ms.ToArray()
    $ms.Dispose()
    return ,$bytes
}

$sizes = @(16, 20, 24, 32, 48, 64, 128, 256)
$entries = @()
foreach ($s in $sizes) {
    $bmp = Render-ClockBitmap -Size $s
    $payload = if ($s -le 64) { Convert-BitmapToDibPayload -Bmp $bmp } else { Convert-BitmapToPngPayload -Bmp $bmp }
    $entries += [PSCustomObject]@{
        Size = $s
        Bmp = $bmp
        Payload = $payload
    }
}

$outDir = Split-Path -Parent (Resolve-Path -LiteralPath (Split-Path -Parent $OutIco) -ErrorAction SilentlyContinue)
if (-not (Test-Path (Split-Path -Parent $OutIco))) {
    New-Item -ItemType Directory -Path (Split-Path -Parent $OutIco) -Force | Out-Null
}

$fs = [System.IO.File]::Open($OutIco, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write)
$bw = New-Object System.IO.BinaryWriter($fs)
# ICONDIR
$bw.Write([uint16]0) # Reserved
$bw.Write([uint16]1) # Type = ICON
$bw.Write([uint16]$entries.Count)

$offset = 6 + 16 * $entries.Count
foreach ($e in $entries) {
    $dimByte = if ($e.Size -ge 256) { [byte]0 } else { [byte]$e.Size }
    $bw.Write($dimByte) # bWidth
    $bw.Write($dimByte) # bHeight
    $bw.Write([byte]0)  # bColorCount
    $bw.Write([byte]0)  # bReserved
    $bw.Write([uint16]1) # wPlanes
    $bw.Write([uint16]32) # wBitCount
    $bw.Write([uint32]$e.Payload.Length)
    $bw.Write([uint32]$offset)
    $offset += $e.Payload.Length
}
foreach ($e in $entries) {
    [byte[]]$buf = $e.Payload
    $bw.Write($buf)
}
$bw.Flush()
$bw.Dispose()
$fs.Dispose()

if ($PreviewPng -ne "") {
    $previewDir = Split-Path -Parent $PreviewPng
    if ($previewDir -and -not (Test-Path $previewDir)) {
        New-Item -ItemType Directory -Path $previewDir -Force | Out-Null
    }
    $previewSizes = @(16, 24, 32, 48, 128)
    $sheet = New-Object System.Drawing.Bitmap(440, 320, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $pg = [System.Drawing.Graphics]::FromImage($sheet)
    $pg.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
    $darkBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 32, 34, 38))
    $lightBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 242, 244, 248))
    $pg.FillRectangle($darkBrush, 0, 0, 440, 160)
    $pg.FillRectangle($lightBrush, 0, 160, 440, 160)
    $darkBrush.Dispose()
    $lightBrush.Dispose()

    $x = 20
    foreach ($ps in $previewSizes) {
        $match = $entries | Where-Object { $_.Size -eq $ps } | Select-Object -First 1
        $yDark = [int](80 - $ps / 2)
        $yLight = [int](240 - $ps / 2)
        $pg.DrawImage($match.Bmp, $x, $yDark, $ps, $ps)
        $pg.DrawImage($match.Bmp, $x, $yLight, $ps, $ps)
        $x += $ps + 24
    }
    $pg.Dispose()
    $sheet.Save($PreviewPng, [System.Drawing.Imaging.ImageFormat]::Png)
    $sheet.Dispose()
}

if ($OutPng128 -ne "") {
    $pngDir = Split-Path -Parent $OutPng128
    if ($pngDir -and -not (Test-Path $pngDir)) {
        New-Item -ItemType Directory -Path $pngDir -Force | Out-Null
    }
    $match128 = $entries | Where-Object { $_.Size -eq 128 } | Select-Object -First 1
    $match128.Bmp.Save($OutPng128, [System.Drawing.Imaging.ImageFormat]::Png)
}

foreach ($e in $entries) { $e.Bmp.Dispose() }
Write-Output "Generated $OutIco ($((Get-Item $OutIco).Length) bytes, $($entries.Count) resolutions)"
