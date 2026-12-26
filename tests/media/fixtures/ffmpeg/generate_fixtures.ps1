param(
    [string]$FfmpegPath = "ffmpeg",
    [string]$OutputDirectory = $PSScriptRoot
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $OutputDirectory)) {
    New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
}
$out = (Resolve-Path -LiteralPath $OutputDirectory).Path

function Invoke-Ffmpeg {
    param([string[]]$Arguments)
    & $FfmpegPath -hide_banner -loglevel error -y @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "ffmpeg failed with exit code $LASTEXITCODE for: $($Arguments -join ' ')"
    }
}

Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "testsrc2=size=160x120:rate=10:duration=1",
    "-c:v", "mpeg4", "-q:v", "8", "-pix_fmt", "yuv420p", "-an",
    (Join-Path $out "video_only.mp4")
)

Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=1",
    "-ac", "2", "-c:a", "aac", "-b:a", "48k",
    (Join-Path $out "audio_only.m4a")
)

Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "testsrc2=size=160x120:rate=10:duration=1",
    "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=1",
    "-map", "0:v", "-map", "1:a",
    "-c:v", "mpeg4", "-q:v", "8", "-pix_fmt", "yuv420p",
    "-c:a", "aac", "-b:a", "48k", "-ac", "2",
    (Join-Path $out "av.mp4")
)

Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "testsrc2=size=160x120:rate=10:duration=1",
    "-c:v", "mpeg4", "-q:v", "8", "-pix_fmt", "yuv420p", "-an",
    "-f", "m4v",
    (Join-Path $out "raw_video.m4v")
)

Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "testsrc2=size=160x120:rate=10:duration=1",
    "-c:v", "mpeg4", "-q:v", "8", "-pix_fmt", "yuv420p", "-an",
    "-output_ts_offset", "5", "-avoid_negative_ts", "disabled",
    (Join-Path $out "late_start.mp4")
)

Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "testsrc2=size=64x48:rate=1:duration=1",
    "-frames:v", "1",
    (Join-Path $out "still.bmp")
)

Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=1",
    "-filter_complex", "pan=5.1|FL=c0|FR=c0|FC=c0|LFE=c0|BL=c0|BR=c0",
    "-c:a", "aac", "-b:a", "48k",
    (Join-Path $out "surround_51.m4a")
)

$richBase = Join-Path $out "rich_base.mkv"
Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "testsrc2=size=160x120:rate=10:duration=1",
    "-vf", "setsar=4/3,format=yuv420p,setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=limited",
    "-c:v", "ffv1", "-an",
    $richBase
)
Invoke-Ffmpeg @(
    "-display_rotation", "90", "-i", $richBase, "-c", "copy",
    (Join-Path $out "rich_video.mkv")
)
Remove-Item -LiteralPath $richBase -Force

$captionFile = Join-Path $out "caption.srt"
[System.IO.File]::WriteAllText(
    $captionFile,
    "1`n00:00:00,000 --> 00:00:00,810`nSynthetic caption`n",
    (New-Object System.Text.UTF8Encoding($false))
)
Invoke-Ffmpeg @(
    "-f", "lavfi", "-i", "testsrc2=size=160x120:rate=10:duration=1",
    "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000:duration=1",
    "-f", "lavfi", "-i", "sine=frequency=660:sample_rate=48000:duration=1",
    "-i", $captionFile,
    "-map", "0:v", "-map", "1:a", "-map", "2:a", "-map", "3:s",
    "-c:v", "mpeg4", "-q:v", "8", "-pix_fmt", "yuv420p",
    "-c:a", "aac", "-ac", "1", "-b:a", "32k", "-c:s", "srt",
    "-metadata:s:a:0", "language=eng", "-metadata:s:a:0", "title=English",
    "-metadata:s:a:1", "language=fra", "-metadata:s:a:1", "title=French",
    "-metadata:s:s:0", "language=eng", "-metadata:s:s:0", "title=Captions",
    (Join-Path $out "multi_stream.mkv")
)
Remove-Item -LiteralPath $captionFile -Force

$invalid = New-Object byte[] 512
for ($i = 0; $i -lt $invalid.Length; $i++) {
    $invalid[$i] = [byte](($i * 37 + 11) % 256)
}
[System.IO.File]::WriteAllBytes((Join-Path $out "invalid.bin"), $invalid)
[System.IO.File]::WriteAllBytes((Join-Path $out "empty.bin"), [byte[]]@())

$videoBytes = [System.IO.File]::ReadAllBytes((Join-Path $out "video_only.mp4"))
$truncatedLength = [int]([Math]::Floor($videoBytes.Length * 0.4))
$truncated = New-Object byte[] $truncatedLength
[System.Array]::Copy($videoBytes, $truncated, $truncatedLength)
[System.IO.File]::WriteAllBytes((Join-Path $out "truncated.mp4"), $truncated)

$corrupt = [byte[]]$videoBytes.Clone()
for ($i = 0; $i -lt 256 -and $i -lt $corrupt.Length; $i++) {
    $corrupt[$i] = 0
}
[System.IO.File]::WriteAllBytes((Join-Path $out "corrupt.mp4"), $corrupt)
[System.IO.File]::WriteAllBytes((Join-Path $out "video_misnamed.dat"), $videoBytes)
