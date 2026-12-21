# ObjCnt

ObjCnt learns object types from rectangles and counts their crossings in a video or camera stream. It runs locally on Windows as a 32-bit desktop application. The app includes light and dark themes, labeled detections, seven-segment totals and a live table for individual types.

## YOLO11n quick start

1. **YOLO11n** is the default on first launch. Check the title bar. To change it, select an input in **Settings**, choose **Detector → YOLO11n** and save with **OK**. The app remembers the detector.
2. Open **Objects**, load an image or freeze a preview, select a rectangle around one whole object, enter a name and click **Save**. Choose the same type to add more examples from different viewpoints. The YOLO mode also saves a color template.
3. Start with **Match %** at **82**. Check **Preview** for labeled boxes before choosing the line and clicking **Start**. Adjust the threshold using real clips from your camera.

**Upgrading from Template** — the original training frames were never stored. Old templates remain usable in Template mode. In YOLO mode the Examples column counts usable neural examples. For every zero row, choose that existing type under Objects and add at least one new rectangle. Preview is available while learning. Counting requires examples for every type. A saved log includes the detector in the source label.

## Install or run portable

- **Installer** — run `ObjCnt-Setup.exe` and choose whether to add a desktop shortcut. It installs for the current Windows user under `%LOCALAPPDATA%\Programs\ObjCnt`. Open **ObjCnt** from Start. Use Windows installed apps to uninstall. Your saved objects and history remain in the data directory.
- **Portable** — extract the complete ZIP and run `ObjCnt.exe`. Keep the `ai` folder, both VLC DLLs, `plugins`, `lua`, `tests` and `licenses` with it. Avoid mixing 64-bit VLC files into this folder.
- **YOLO dependencies** — target Windows 10/11 with the Microsoft VC++ x86 runtime. Leave the installer runtime component enabled. If needed, run the included `vc_redist.x86.exe` even on 64-bit PCs. Check that `ai` contains `yolo11n.onnx`, `onnxruntime.dll` and `onnxruntime_providers_shared.dll`. The app reports failures and never changes detection modes automatically.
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

Data is stored in `%LOCALAPPDATA%\ObjCnt\counts.sqlite3`. Tables are `classes`, `samples` and `runs`. The app stores learned feature vectors, color grids and sizes, type names, notes, UTC times, source label, direction and counts. The training images and video frames are not archived. For IP sources the label uses the host and optional port. Credentials entered in Settings are visible there. The database is local and unencrypted. Close the program before copying it for backup.

## Model and limitations

### YOLO11n with custom examples

The frozen YOLO11n network runs on the CPU using ONNX Runtime. ObjCnt scales the 640 × 360 frame to 384 × 216 RGB and adds four rows of padding above and below. YOLO predicts 1,764 candidate boxes and provides a stride-8 feature map. For each training rectangle, the app samples 64 channels at the center and four quadrant centers, subtracts the channel background means and normalizes the resulting 320 numbers. SQLite stores this descriptor in `samples.yolo11_p3`. Saving takes one forward pass. The app does not fine-tune network weights.

At runtime the custom classifier compares each eligible YOLO box against saved examples using cosine similarity. The highest qualifying example supplies its type. Predicted width and height must each be between 45% and 200% of the example size. A match setting of 82 means a minimum similarity of 0.82. This is a similarity threshold, independent of YOLO's original COCO class probabilities. A missing YOLO box cannot be recovered by lowering this threshold. Very small objects, clutter and unfamiliar shapes can be missed. Recheck your own footage with hand counts.

### Template mode

Each rectangle teaches a 6 × 6 grid of mean colors with a reference width and height. ObjCnt compares every example at 80%, 100% and 120% scale using summed-area tables. Match is a similarity setting from 60 to 99. A setting of 82 allows a root-mean-square channel difference up to 36 on a 0–255 scale. Raise it for fewer false detections. Lower it for more tolerance.

### Both modes

Overlapping candidates compete across types. The strongest matches remain, up to 256 boxes per frame. Each type has its own velocity-based center tracker. A three-pixel band around the line reduces jitter. The detector runs on the CPU. More examples and smaller rectangles increase processing time.

Use this template model for visually distinct objects with consistent lighting, pose and scale. The smallest training rectangle is 18 × 18 processed pixels. Include some outline or texture. Uniform backgrounds, similar types, fast motion, rotation and overlapping objects can cause missed or duplicate counts. Additional examples can help. Validate with manually counted footage before relying on results.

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
| app/yolo.h | ONNX inference, YOLO proposals and custom classification |
| app/learn.h, model.h | Rectangle selection, image loading, template learning and detection |
| app/counter.h, capture.h | Direction tracking and libVLC video callbacks |
| app/log.h | SQLite type, model and session storage |
| tests/ | Synthetic video, matching image and C++ regression tests |
| third_party/ | Win32 libVLC SDK and runtime, ONNX Runtime and model, SQLite amalgamation, NSIS and notices |

The supplied Windows binaries were cross-built using MinGW-w64 and NSIS. The regression suite was run on Linux with the included synthetic media. Native VS2010, Windows GUI, physical camera and installer execution still need Windows validation.

## YOLO model source

The bundled [YOLO11n model](https://huggingface.co/webnn/yolo11n/blob/9c5acfdd74aaff2d0f47c51b878506361039a51f/onnx/yolo11n.onnx) is marked AGPL-3.0. Review the license before redistribution. The source package includes the model, the [preparation script](tools/prepare_yolo.py) and [checksums and notices](third_party/ai/licenses/YOLO11n.txt). To reproduce the model from the pinned original, run `python tools/prepare_yolo.py path/to/original.onnx` with Python, ONNX 1.17.0 and NumPy 1.26.4. This optional step changes the input geometry and exposes a neural feature map. Building and running ObjCnt use the bundled file directly.
