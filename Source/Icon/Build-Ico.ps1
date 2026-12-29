$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing

# Always use the supplied artwork. Never resize a previous build's output.
function Get-LogoFrame([Drawing.Bitmap]$source,[int]$size) {
    $target=[Drawing.Bitmap]::new($size,$size,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics=[Drawing.Graphics]::FromImage($target)
    $attr=[Drawing.Imaging.ImageAttributes]::new()
    $mem=[IO.MemoryStream]::new()
    try {
        $graphics.CompositingMode='SourceCopy'
        $graphics.InterpolationMode='HighQualityBicubic'
        $graphics.PixelOffsetMode='Half'
        $attr.SetWrapMode([Drawing.Drawing2D.WrapMode]::TileFlipXY)
        $dest=[Drawing.Rectangle]::new(0,0,$size,$size)
        $graphics.DrawImage($source,$dest,0,0,$source.Width,$source.Height,[Drawing.GraphicsUnit]::Pixel,$attr)
        $target.Save($mem,[Drawing.Imaging.ImageFormat]::Png)
        return ,$mem.ToArray()
    } finally {
        $mem.Dispose()
        $attr.Dispose()
        $graphics.Dispose()
        $target.Dispose()
    }
}

function Write-LogoIcon([string]$name,[int[]]$sizes,[hashtable]$frames) {
    $writer=[IO.BinaryWriter]::new([IO.File]::Create((Join-Path $PSScriptRoot $name)))
    try {
        $writer.Write([uint16]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]$sizes.Count)
        $offset=6+16*$sizes.Count
        foreach($size in $sizes) {
            # ICO uses 0 for 256. The master stores its true size in the PNG IHDR.
            $side=if($size -ge 256){0}else{$size}
            $writer.Write([byte[]]($side,$side,0,0,1,0,32,0))
            $writer.Write([int]$frames[$size].Length)
            $writer.Write([int]$offset)
            $offset+=$frames[$size].Length
        }
        foreach($size in $sizes){$writer.Write([byte[]]$frames[$size])}
    } finally { $writer.Dispose() }
}

$original=[Drawing.Bitmap]::new((Join-Path $PSScriptRoot 'S-Keys Logo.png'))
try {
    if($original.Width -ne $original.Height){throw 'Expected a square S-Keys Logo.png.'}
    $shellSizes=@(16,20,24,32,40,48,50,60,64,80,96,128,256)
    $frames=@{}
    foreach($size in ($shellSizes + 512)){$frames[$size]=Get-LogoFrame $original $size}
    [IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'S-Keys.png'),$frames[512])
    Write-LogoIcon 'S-Keys.ico' @(512) $frames
    Write-LogoIcon 'Windows.ico' $shellSizes $frames
    Write-Host "Created S-Keys.ico (512x512 PNG) and Windows.ico ($($shellSizes.Count) sizes) from S-Keys Logo.png."
} finally { $original.Dispose() }
