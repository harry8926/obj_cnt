# ObjCnt

ObjCnt learns object types from rectangles and counts their crossings in a video or camera stream. It runs locally on Windows as a 32-bit desktop application. The app includes light and dark themes, labeled detections, seven-segment totals and a live table for individual types.

[Find and track an object](#find-and-track-an-object) · [Architecture](#architecture) · [Tracking and crossing rules](#tracking-and-crossing-rules) · [Troubleshooting](#troubleshooting)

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

## Find and track an object

1. **Check the examples.** Choose the input and detector in **Settings**. Confirm that the object type has at least one example for that detector in the main table. If it shows zero, [teach the type](#teach-your-own-objects) using a frame from the same camera.
2. **Find it in Preview.** Watch one object approach the intended counting area. Look for a box around the whole object and a label that stays correct as it moves. Check a few frames without the object too. Preview shows detections only. Tracking and counting begin when you press **Start**.
3. **Choose a clear crossing point.** Click the preview where objects are separated and visible on both sides of the line. Choose **Down** for objects entering from the top, **Up** for entry from the bottom, **Right** for entry from the left or **Left** for entry from the right.
4. **Click Start.** Video files restart at the beginning. An active camera preview can continue from the live frame. ObjCnt follows every learned type automatically. The rectangle you drew during learning supplies an example, and the detector searches the full frame.
5. **Verify one pass.** Watch the center of the object's box cross the line. Check that the correct type's IN or OUT total changes once. The large displays sum the counts across all types. Repeat with a second object and compare the totals with a manual count.

The label identifies a type, such as **Parcel**. Two parcels can have the same label and separate tracks. The UI does not display persistent object IDs.

## Count and review

Choose the IN direction before starting. Click the preview to position the line. Up and Down use a horizontal line. Left and Right use a vertical line. The opposite direction counts as OUT. A returning object can count in both directions. An object that stays on one side contributes zero.

**Start** resets all totals and locks the type list and line. **End**, file completion or a stream interruption with received frames opens the save dialog. Add a session note and click **Save** to store one row per type in a single transaction. **Log** supports editing counts and notes or deleting individual rows.

Data is stored in `%LOCALAPPDATA%\ObjCnt\counts.sqlite3`. Tables are `classes`, `samples` and `runs`. The app stores learned feature vectors, color grids and sizes, type names, notes, UTC times, source label, direction and counts. The training images and video frames are not archived. For IP sources the label uses the host and optional port. Credentials entered in Settings are visible there. The database is local and unencrypted. Close the program before copying it for backup.

## Architecture

```text
LEARNING
Image or frozen frame -> Rectangle + type name + note
                      -> Extract example -> SQLite (classes, samples)
                                                    |
                                         Load examples into memory
                                                    |
VIDEO                                               v
File / USB / IP -> libVLC -> 640 x 360 frame -> Selected detector
                                                    |
                                            Labeled boxes
                                             /          \
                                   Preview overlay     Start counting
                                                            |
                                                Group centers by type
                                                            |
                                                Match tracks over time
                                                            |
                                                Check line crossings
                                                            |
                                          Per-type counts + IN/OUT totals
                                                            |
                                              End -> Save -> SQLite (runs)
```

The Win32 dialog handles controls, drawing and saving. The libVLC callback processes each delivered frame and publishes its boxes with the same image. During counting it also updates the tracks. The UI reads the latest results on a timer, so repainting the same frame cannot add a crossing.

| Follow the data | Source | Responsibility |
| --- | --- | --- |
| Teach | [learn.h](app/learn.h) | Read the selected rectangle and save an example with its type. |
| Capture | [capture.h](app/capture.h) · `Capture::display` | Receive decoded pixels and invoke the selected detector. |
| Detect | [yolo.h](app/yolo.h) · `Yolo::detect` or [model.h](app/model.h) · `Matcher::detect` | Find candidate boxes, assign types and remove overlapping duplicates. |
| Group | [model.h](app/model.h) · `Session::count` | Convert boxes to center points and send each type to its own counter. |
| Track | [counter.h](app/counter.h) · `Counter::track` | Associate centers with previous tracks and count changes of side. |
| Review | [main.cpp](app/main.cpp) · `totals`, `finish` and [log.h](app/log.h) · `Log::saveSession` | Display totals and save one row per type when the operator confirms. |

## How ObjCnt finds objects

### YOLO11n with custom examples

The frozen YOLO11n network runs on the CPU using ONNX Runtime. ObjCnt scales the 640 × 360 frame to 384 × 216 RGB and adds four rows of padding above and below. YOLO predicts 1,764 candidate boxes and provides a stride-8 feature map. For each training rectangle, the app samples 64 channels at the center and four quadrant centers, subtracts the channel background means and normalizes the resulting 320 numbers. SQLite stores this descriptor in `samples.yolo11_p3`. Saving takes one forward pass. The app does not fine-tune network weights.

At runtime the custom classifier compares each eligible YOLO box against saved examples using cosine similarity. The highest qualifying example supplies its type. Predicted width and height must each be between 45% and 200% of the example size. A match setting of 82 means a minimum similarity of 0.82. This is a similarity threshold, independent of YOLO's original COCO class probabilities. A missing YOLO box cannot be recovered by lowering this threshold. Very small objects, clutter and unfamiliar shapes can be missed. Recheck your own footage with hand counts.

### Template mode

Each rectangle teaches a 6 × 6 grid of mean colors with a reference width and height. ObjCnt compares every example at 80%, 100% and 120% scale using summed-area tables. Match is a similarity setting from 60 to 99. A setting of 82 allows a root-mean-square channel difference up to 36 on a 0–255 scale. Raise it for fewer false detections. Lower it for more tolerance.

### Removing duplicate detections

Both detectors rank candidate boxes by match quality. ObjCnt keeps the strongest box first and discards a weaker box if their intersection covers **more than half the smaller box**. This rule applies across types. Up to 256 boxes survive per processed frame. Two real objects that overlap heavily can therefore appear as one detection.

## Tracking and crossing rules

ObjCnt uses a velocity-based center tracker. All distances below refer to the 640 × 360 processing frame, regardless of the window size.

1. **Predict.** Each track stores the last center, velocity, last known side and number of missed frames. The predicted center is `last center + velocity × dt`, where `dt = missed frames + 1`.
2. **Match.** For the same type, consider detections less than `32 × sqrt(dt)` pixels from the prediction. Process the nearest pairs first. Each track and detection can be used once per frame.
3. **Update.** A match updates the center and velocity. An unmatched detection starts a new track. A track survives four consecutive missed frames and expires on the fifth. A new track starts without adding a count.
4. **Count.** For Up or Down, compare the center's **y** coordinate with the horizontal line. For Left or Right, compare **x** with the vertical line. Within three pixels on either side, keep the previous side. Once the center reaches the opposite side beyond that band, increment IN for the selected direction or OUT for the reverse.

### Example with Down selected

With the line at `y = 180`, the neutral band covers `177–183` inclusive. Assume all detections belong to the same track.

| Center y | Tracker decision | Running IN / OUT |
| ---: | --- | --- |
| 170 | First seen above the line | 0 / 0 |
| 179 | Inside the band, remember above | 0 / 0 |
| 182 | Still inside the band | 0 / 0 |
| 186 | Now below the line, count IN | 1 / 0 |
| 190 | Still below, no new crossing | 1 / 0 |
| 175 | Back above the line, count OUT | 1 / 1 |

The log records crossings. A single object can contribute several crossings if it turns around. Tracks exist only during the run, and the database does not store individual trajectories.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| No box appears | Check the active detector and example count. Add a clear example at the size seen near the line. Lower **Match %** a few points if the label appears intermittently. |
| Empty background gets a label | Raise **Match %** and teach a tighter rectangle with less background. |
| A label changes near the line | Add examples of both types under the same lighting. Each type has its own tracker, so changing labels can break a track. |
| A box appears but the count stays zero | Confirm **Start** is active and the center moves beyond the neutral band on both sides. A track first seen on the far side has no earlier crossing to count. |
| Objects merge or counts are missed | Move the line away from overlaps. Check for skipped frames or gaps longer than four processed frames. Fast objects can move beyond the tracker's matching distance. |
| IN and OUT appear reversed | Select the direction that objects travel when entering, then start a new run. |

The smallest training rectangle is 18 × 18 processed pixels. Include some outline or texture. Template mode works best with visually distinct objects under consistent lighting, pose and scale. Both detectors run on the CPU. More examples increase processing time. Validate with manually counted footage before relying on results.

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
