# make_icon.ps1 - Tao file icon.ico cho MoKhoaTep
# Su dung System.Drawing de ve icon hinh "o khoa mo" voi nhieu kich thuoc, dong goi vao .ico.
# Chay: powershell -ExecutionPolicy Bypass -File resources\make_icon.ps1

Add-Type -AssemblyName System.Drawing

$ErrorActionPreference = 'Stop'

function New-LockBitmap {
    param([int]$Size)

    $bmp = New-Object System.Drawing.Bitmap $Size, $Size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality

    $g.Clear([System.Drawing.Color]::Transparent)

    $s = [float]$Size

    # ===== Nen tron, gradient xanh duong =====
    $padding = $s * 0.06
    $rectF = New-Object System.Drawing.RectangleF $padding, $padding, ($s - 2*$padding), ($s - 2*$padding)
    $bgPath = New-Object System.Drawing.Drawing2D.GraphicsPath
    $r = $s * 0.20  # bo goc
    $bgPath.AddArc($rectF.X, $rectF.Y, $r, $r, 180, 90) | Out-Null
    $bgPath.AddArc($rectF.Right - $r, $rectF.Y, $r, $r, 270, 90) | Out-Null
    $bgPath.AddArc($rectF.Right - $r, $rectF.Bottom - $r, $r, $r, 0, 90) | Out-Null
    $bgPath.AddArc($rectF.X, $rectF.Bottom - $r, $r, $r, 90, 90) | Out-Null
    $bgPath.CloseFigure()

    $colTop = [System.Drawing.Color]::FromArgb(255, 60, 140, 230)
    $colBot = [System.Drawing.Color]::FromArgb(255, 25, 80, 175)
    $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush $rectF, $colTop, $colBot, ([System.Drawing.Drawing2D.LinearGradientMode]::Vertical)
    $g.FillPath($brush, $bgPath)
    $brush.Dispose()

    # Vien sang nhe
    $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(80, 255, 255, 255)), ([float]($s * 0.025))
    $g.DrawPath($pen, $bgPath)
    $pen.Dispose()
    $bgPath.Dispose()

    # ===== Bieu tuong o khoa (mau trang) =====
    # Than khoa la hinh chu nhat bo tron
    $bodyW = $s * 0.50
    $bodyH = $s * 0.38
    $bodyX = ($s - $bodyW) / 2
    $bodyY = $s * 0.48
    $bodyR = $s * 0.08
    $bodyPath = New-Object System.Drawing.Drawing2D.GraphicsPath
    $bodyPath.AddArc($bodyX, $bodyY, $bodyR, $bodyR, 180, 90) | Out-Null
    $bodyPath.AddArc($bodyX + $bodyW - $bodyR, $bodyY, $bodyR, $bodyR, 270, 90) | Out-Null
    $bodyPath.AddArc($bodyX + $bodyW - $bodyR, $bodyY + $bodyH - $bodyR, $bodyR, $bodyR, 0, 90) | Out-Null
    $bodyPath.AddArc($bodyX, $bodyY + $bodyH - $bodyR, $bodyR, $bodyR, 90, 90) | Out-Null
    $bodyPath.CloseFigure()

    $bodyBrush = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::White)
    $g.FillPath($bodyBrush, $bodyPath)
    $bodyBrush.Dispose()
    $bodyPath.Dispose()

    # Quai khoa (shackle) - hinh chu U mo
    $shackleStroke = [float]($s * 0.085)
    $shackleW = $s * 0.30
    $shackleH = $s * 0.30
    $shackleX = ($s - $shackleW) / 2
    $shackleY = $s * 0.24

    $shacklePen = New-Object System.Drawing.Pen ([System.Drawing.Color]::White), $shackleStroke
    $shacklePen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $shacklePen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    # Ve nua tren cua hinh oval (quai khoa khep)
    $g.DrawArc($shacklePen, $shackleX, $shackleY, $shackleW, $shackleH * 1.6, 180, 180) | Out-Null
    # Hai canh thang xuong than khoa
    $leftX = $shackleX
    $rightX = $shackleX + $shackleW
    $topY = $shackleY + ($shackleH * 1.6) / 2
    $bottomY = $bodyY + $s * 0.02
    $g.DrawLine($shacklePen, $leftX, $topY, $leftX, $bottomY) | Out-Null
    $g.DrawLine($shacklePen, $rightX, $topY, $rightX, $bottomY) | Out-Null
    $shacklePen.Dispose()

    # Lo khoa (hinh tron + canh nho phia duoi)
    $keyholeR = $s * 0.07
    $keyholeX = $s / 2 - $keyholeR
    $keyholeY = $bodyY + $bodyH * 0.30
    $keyholeBrush = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 25, 80, 175))
    $g.FillEllipse($keyholeBrush, $keyholeX, $keyholeY, $keyholeR * 2, $keyholeR * 2)
    # Canh nho xuong duoi
    $g.FillRectangle($keyholeBrush, ($s/2 - $keyholeR * 0.45), ($keyholeY + $keyholeR * 1.4), $keyholeR * 0.9, $keyholeR * 1.4)
    $keyholeBrush.Dispose()

    $g.Dispose()
    return $bmp
}

function Save-IcoFromBitmaps {
    param(
        [System.Drawing.Bitmap[]]$Bitmaps,
        [string]$OutPath
    )

    # Encode tat ca bitmap thanh PNG (de Vista+ hieu trong ICO)
    $pngs = New-Object System.Collections.Generic.List[byte[]]
    $sizes = New-Object System.Collections.Generic.List[int]
    foreach ($bmp in $Bitmaps) {
        $ms = New-Object System.IO.MemoryStream
        $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
        $pngs.Add($ms.ToArray())
        $sizes.Add($bmp.Width)
        $ms.Dispose()
    }

    $count = $pngs.Count
    $fs = [System.IO.File]::Create($OutPath)
    $bw = New-Object System.IO.BinaryWriter $fs

    # ICONDIR (6 bytes)
    $bw.Write([UInt16]0)        # Reserved
    $bw.Write([UInt16]1)        # Type = 1 (icon)
    $bw.Write([UInt16]$count)   # # of images

    # ICONDIRENTRY (16 bytes moi cai)
    $offset = 6 + 16 * $count
    for ($i = 0; $i -lt $count; $i++) {
        $sz = $sizes[$i]
        $pngLen = $pngs[$i].Length
        $b = if ($sz -ge 256) { 0 } else { $sz }
        $bw.Write([byte]$b)             # bWidth
        $bw.Write([byte]$b)             # bHeight
        $bw.Write([byte]0)              # bColorCount
        $bw.Write([byte]0)              # bReserved
        $bw.Write([UInt16]1)            # wPlanes
        $bw.Write([UInt16]32)           # wBitCount
        $bw.Write([UInt32]$pngLen)      # dwBytesInRes
        $bw.Write([UInt32]$offset)      # dwImageOffset
        $offset += $pngLen
    }

    # Pixel/PNG data
    foreach ($p in $pngs) {
        $bw.Write($p)
    }

    $bw.Flush()
    $bw.Close()
    $fs.Close()
}

$outPath = Join-Path $PSScriptRoot 'icon.ico'
Write-Host "Tao icon.ico voi nhieu kich thuoc..."

$sizes = @(16, 20, 24, 32, 40, 48, 64, 96, 128, 256)
$bitmaps = New-Object System.Collections.Generic.List[System.Drawing.Bitmap]
foreach ($s in $sizes) {
    $bitmaps.Add((New-LockBitmap -Size $s))
}

Save-IcoFromBitmaps -Bitmaps $bitmaps -OutPath $outPath

foreach ($b in $bitmaps) { $b.Dispose() }

$info = Get-Item $outPath
Write-Host "OK: $($info.FullName) ($([math]::Round($info.Length / 1KB, 1)) KB)"
