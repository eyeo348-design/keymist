# FFmpeg native-backend test fixtures

These files are tiny, synthetic media fixtures used only by the FFmpeg-enabled
tests of `keymist_media_tests` (`tests/media/ffmpeg_backend_test.cpp`). They are
not application resources and are not installed or shipped with Keymist.

## Origin and license

All files in this directory are generated test data created for the Keymist
test suite with FFmpeg's synthetic `lavfi` sources (`testsrc2` and `sine`) or by
deterministically modifying those generated files (copying, truncating, or
zeroing bytes). They contain no third-party recorded audio, video, images,
subtitles, or other copyrighted media.

The fixture files and the generation script are dedicated to the public domain
under **CC0 1.0 Universal** to the extent possible under law. This dedication
applies only to these generated test fixtures and does not change the license of
the rest of the Keymist repository.

FFmpeg itself is not included in this directory. The script requires an
installed `ffmpeg` executable to regenerate the fixtures; the generated files
are checked in so the test suite does not depend on FFmpeg command-line tools at
build or test time.

## Regenerating

The fixtures were generated with FFmpeg 9.1 (`gyan.dev` full shared build) on
Windows using `generate_fixtures.ps1`:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\generate_fixtures.ps1 `
    -FfmpegPath C:\path\to\ffmpeg.exe
```

Pass `-OutputDirectory <dir>` to write into another directory. Minor container
size and bitrate differences between FFmpeg versions are expected; the tests
assert stable container, stream, and timing properties rather than exact file
sizes.

## Fixture manifest

| File | Synthetic origin / construction | Purpose |
|------|---------------------------------|---------|
| `video_only.mp4` | `testsrc2` MPEG-4 Part 2 video, 160x120, 10 fps, 1 s, `yuv420p`, no audio | Basic video-only MP4 probing |
| `audio_only.m4a` | `sine` AAC stereo audio, 48 kHz, 1 s | Basic audio-only MP4/M4A probing |
| `av.mp4` | `testsrc2` MPEG-4 Part 2 video + `sine` AAC stereo audio, 1 s | Audio/video container with two streams |
| `multi_stream.mkv` | Matroska with one MPEG-4 video stream, two mono AAC audio streams (English/French titles), and one English SubRip subtitle stream | Multiple streams, stream tags, subtitle streams |
| `raw_video.m4v` | Raw MPEG-4 video elementary stream (`-f m4v`), no container duration, nominal 10 fps / average 25 fps | Missing container/stream duration, nominal vs. average frame rate |
| `rich_video.mkv` | FFV1 video in Matroska with 4:3 sample aspect ratio, BT.709 primaries/transfer/matrix, limited range, progressive scan, and display-matrix rotation | Color, scan, aspect ratio, timebase, orientation metadata paths |
| `still.bmp` | Single-frame 64x48 24-bit BMP image | Still-image classification and image metadata |
| `late_start.mp4` | MP4 generated with `-output_ts_offset 5 -avoid_negative_ts disabled` | Non-zero start time and exact timestamp range conversion |
| `surround_51.m4a` | `sine` AAC 5.1-channel audio, 48 kHz, 1 s | Standard 5.1 channel layout and channel count |
| `video_misnamed.dat` | Copy of `video_only.mp4` with a `.dat` extension | Container detection does not trust file extension |
| `invalid.bin` | 512 deterministic non-media bytes | Invalid media error translation |
| `empty.bin` | Zero-byte file | Empty media error translation |
| `corrupt.mp4` | Copy of `video_only.mp4` with the first 256 bytes zeroed | Corrupt content error translation |
| `truncated.mp4` | First 40% of `video_only.mp4` bytes (missing `moov` atom) | Truncated media error translation |
