# ObjCnt

ObjCnt learns object types from rectangles and counts their crossings in a video or camera stream. It runs locally on Windows as a 32-bit desktop application. The app includes light and dark themes, labeled detections, seven-segment totals and a live table for individual types.

## Install or run portable

- **Installer** — run `ObjCnt-Setup.exe` and choose whether to add a desktop shortcut. It installs for the current Windows user under `%LOCALAPPDATA%\Programs\ObjCnt`. Open **ObjCnt** from Start. Use Windows installed apps to uninstall. Your saved objects and history remain in the data directory.
- **Portable** — extract the complete ZIP and run `ObjCnt.exe`. Keep both VLC DLLs, `plugins`, `lua`, `tests` and `licenses` with it. Avoid mixing 64-bit VLC files into this folder.
- The supplied executables are unsigned. The runtime needs no internet, Python, separate VLC installation or database server. An IP camera needs a network connection to the camera.

## Try the included eight-second video

1. Open **Objects → Demo image**. Drag a rectangle around the orange parcel on the left. Include a slim strip of background on every side. Aim for 64 × 64 processed pixels, as shown next to the selection. Name it **Parcel**, enter an optional note and click **Save**.
2. Open **Objects → Demo image** again. Keep **+ New type** selected. Draw a similar rectangle around the green ring, name it **Ring** and save.
3. Open **Settings**, select **Test video (built-in)**, keep **Match %** at 82 and click **OK**. Choose **Down** and keep the horizontal line centered.
4. Click **Preview** to check the labels. Click **Start** to replay the video from the beginning and count. At the end, save the results and open **Log**.

| Type | IN | OUT |
| --- | ---: | ---: |
| Parcel | 2 | 0 |
| Ring | 0 | 1 |

The automated test uses rectangles with top-left coordinates (88, 80) and (288, 216), both 64 × 64, in the 640 × 360 image. Manual selections may vary. If labels are missing, try a better centered rectangle or lower the match setting by a few points.

## Teach your own objects

**Image** — open **Objects → Open image** and choose JPEG, PNG, BMP or TIFF. Draw around just one object. Choose a unique name and save. Use representative lighting and the same camera angle and aspect ratio as the counting video.

**Video or camera** — select the source in **Settings**. Choose a file, a USB camera from the DirectShow list or an IP camera stream using RTSP, HTTP or HTTPS. Click **Preview**. When the object is visible, click **Objects** to stop playback and freeze the latest frame. Draw the rectangle and save. **Video frame** restores that frame after viewing a photo. To choose another frame, return to Preview. The app restarts video files from the beginning.

**Edit** — select an existing type in **Objects**. Saving with no rectangle changes its name and note. Drawing a rectangle adds another example to the selected type. Use **Clear rectangle** to discard a selection. **Delete type** removes the type and all its examples after confirmation. Earlier logs keep their original names.

## Count and review

Choose the IN direction before starting. Click the preview to position the line. Up and Down use a horizontal line. Left and Right use a vertical line. The opposite direction counts as OUT. A returning object can count in both directions. An object that stays on one side contributes zero.

**Start** resets all totals and locks the type list and line. **End**, file completion or a stream interruption with received frames opens the save dialog. Add a session note and click **Save** to store one row per type in a single transaction. **Log** supports editing counts and notes or deleting individual rows.

Data is stored in `%LOCALAPPDATA%\ObjCnt\counts.sqlite3`. Tables are `classes`, `samples` and `runs`. The app stores the learned color grids and sizes, type names, notes, UTC times, source label, direction and counts. The training images and video frames are not archived. For IP sources the label uses the host and optional port. Credentials entered in Settings are visible there. The database is local and unencrypted. Close the program before copying it for backup.

## Model and limitations

Each rectangle teaches a 6 × 6 grid of mean colors with a reference width and height. ObjCnt compares every example at 80%, 100% and 120% scale using summed-area tables. Match is a similarity setting from 60 to 99. A setting of 82 allows a root-mean-square channel difference up to 36 on a 0–255 scale. Raise it for fewer false detections. Lower it for more tolerance.

Overlapping candidates compete across types. The strongest matches remain, up to 256 boxes per frame. Each type has its own velocity-based center tracker. A three-pixel band around the line reduces jitter. The detector runs on the CPU. More examples and smaller rectangles increase processing time.

Use this template model for visually distinct objects with consistent lighting, pose and scale. The smallest training rectangle is 18 × 18 processed pixels. Include some outline or texture. Uniform backgrounds, similar types, fast motion, rotation and overlapping objects can cause missed or duplicate counts. Additional examples can help. Validate with manually counted footage before relying on results. This version does not train a neural network.

## Offline development

Extract the source to a short path such as `C:\dev\obj_cnt`. Use Visual Studio 2010 C++ with Win32 platform tools and Windows SDK. Open `ObjCnt.sln` or run the following in a Visual Studio 2010 Command Prompt.

```bat
cd /d C:\dev\obj_cnt
build.cmd
installer.cmd
```

The first command script builds Release Win32, stages the runtime and runs ObjTests from the project root. The second rebuilds and uses the bundled NSIS 3.11 compiler to produce `dist\ObjCnt-Setup.exe`. The application and tests use MSVC v100. Installer layout is in `installer\ObjCnt.nsi`. Open `app\gui.rc` in Resource View to edit the dialogs.

| Project path | Purpose |
| --- | --- |
| app/main.cpp, ui.h, gui.rc, ids.h | Window, LCD totals, logs and theme |
| app/learn.h, model.h | Rectangle selection, image loading, template learning and detection |
| app/counter.h, capture.h | Direction tracking and libVLC video callbacks |
| app/log.h | SQLite type, model and session storage |
| tests/ | Synthetic video, matching image and C++ regression tests |
| third_party/ | Win32 libVLC SDK and runtime, SQLite amalgamation, NSIS and notices |

The supplied Windows binaries were cross-built using MinGW-w64 and NSIS. The regression suite was run on Linux with the included synthetic media. Native VS2010, Windows GUI, physical camera and installer execution still need Windows validation.
