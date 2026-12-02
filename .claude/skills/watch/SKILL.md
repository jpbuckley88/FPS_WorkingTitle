---
name: watch
description: Look at a video file (a playtest capture, a screen recording) by turning it into timestamped contact sheets of frames and reading those. Use when the user gives a video path and asks what happens in it, or asks to check a capture for bugs or visual issues. Arguments are the video path, then optionally a timestamp or range and what to look for.
---

# Watch a video

Claude cannot open a video, only images. `watch.ps1` in this folder samples frames with ffmpeg and tiles them into contact sheets, each frame stamped with its video time in the top-left corner. Read the sheets with the Read tool.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .claude/skills/watch/watch.ps1 -Video "<path>" -Out "<scratchpad>\watch\<name>" [-Start s] [-End s] [-Fps n] [-Cols n] [-Rows n] [-TileWidth px]
```

It prints each sheet's path and the seconds it covers. Sheets from different passes can share an output folder; the file name carries the start time and rate. Write them to the session scratchpad, not the repository.

## Method

1. **Overview.** The whole video at the defaults (2 fps, 3 by 3, 640 px tiles). For a video over about three minutes drop to 1 fps or lower so the pass stays under roughly 25 sheets. Read every sheet, and note the time of anything that looks wrong or that the user asked about.
2. **Close passes.** For each moment of interest, sample a few seconds around it densely: `-Start 12 -End 15 -Fps 10`, or `-Fps 30` over a second or less for frame-by-frame (recoil, tracers, explosions, animation pops, a flicker).
3. **Full frames.** Small text and HUD detail are not legible in a 640 px tile. Use `-Cols 1 -Rows 1 -TileWidth 0` over a short range (`-Fps 1` or `2`) to get frames at the video's own resolution, or `-Cols 2 -Rows 2 -TileWidth 0` for four to a sheet.

## Limits to be honest about

- Sampled frames hide anything shorter than the gap between them. Do not report that something "never happens" from the overview alone; make a close pass first.
- Feel (stutter, frame pacing, input lag, animation smoothness) cannot be judged from stills. Say so instead of guessing.
- There is no audio. If speech matters and a transcriber such as Whisper is installed, extract the track with `ffmpeg -i <video> -vn -ar 16000 -ac 1 out.wav` and transcribe it; otherwise say the sound was not checked.
- Give every finding its timestamp, and say whether it was seen in one frame or across several.
