# Component tests CM-1, CM-2, CM-3 (CM-4 to CM-10: last section)

These tests need a camera on USB3 and a camera process on a local socket. They are not run by the unit-test build.
`BenchCapture` is a disabled test of the unit-test executable (`test/ut/BenchTests.cpp`): it runs one `CameraManager`
on the real transport, stores images, and writes the control trace, the images and the figures to `CM_OUT`.
`cm_check.py` decides CM-1 and CM-2 from those files.

Build (from a project that includes this module, unit-test build):

```
fprime-util generate --ut && fprime-util build --ut -j4
UT=build-fprime-automatic-native-ut/bin/Linux/Blackfly_CameraManager_ut_exe
RUN="--gtest_also_run_disabled_tests --gtest_filter=*BenchCapture"
```

Run, USB3 slot at 15 frames per second (capture the USB bytes on the camera's bus `B` at the same time):

```
sudo modprobe usbmon && sudo cat /sys/kernel/debug/usb/usbmon/${B}u > out/usb.txt &
CM_BACKEND=usb3 CM_DEVICE=<serial> CM_SLOT=0 CM_RATE=15 CM_FRAMES=45 CM_OUT=out $UT $RUN
sudo pkill -f usbmon/${B}u
```

Run, socket slot at 1 frame per second (the camera process listens on the socket first):

```
CM_BACKEND=socket CM_DEVICE=/tmp/blackfly-camsim-1.sock CM_SLOT=1 CM_RATE=1 CM_FRAMES=5 CM_OUT=out $UT $RUN
```

Checks:

| Test | Command | Pass |
|---|---|---|
| CM-1 | `cm_check.py traces out/ControlTrace_slot0_seq1.txt out/ControlTrace_slot1_seq1.txt` | exit 0: command, address, length and status agree entry by entry |
| CM-1 | `cm_check.py usbmon out/usb.txt out/ControlTrace_slot0_seq1.txt` | exit 0: every control transfer on the bus carries the GenCP prefix and a known command; the commands and addresses on the bus equal the trace, in order; each leader is followed by its trailer, with no stream data outside a frame; a line that cannot be read fails |
| all | `cm_check.py selftest` | exit 0: the three checkers give the known answer for each of the 12 fixtures in `fixtures/` (also run by unit test `CheckerFixtures`) |
| CM-2 | `cm_check.py image out/image_socket_<n>.raw <image n the camera process sent>` | exit 0: byte equal, for each stored image |
| CM-3 | read `out/figures_usb3.txt` and `out/figures_socket.txt` | `BenchCapture` passes: start within 10000 ms, every requested image stored with indices from 0, none dropped or discarded, no fault event, one start and one stop, trace dump answered `OK`. Recorded, no limit: `resident_kb_*`, `process_cpu_ms_per_image` |

Notes.

- The two traces agree only when both cameras hold the same register values before the start (same model, power-on state).
- The raw image files hold `width * height` bytes: 8-bit pixel formats only.
- The processor time includes the test's buffer handling; it is an upper figure for the component.
- The image the camera process sent comes from that process; its file name is not defined by this component.

## CM-4 to CM-10: against the camera simulator, read back with `ldc_ground`

No camera. The tests are in the unit-test executable (`test/ut/SimTests.cpp`, suite `CameraManagerSim`); they start
`blackfly-camsim` themselves and run `ground_check.py` of this directory on the product files.

```
python3 -m venv ground-venv && ground-venv/bin/pip install <ldc-project>/ground     # the package ldc_ground
export LDC_GROUND_PYTHON=$PWD/ground-venv/bin/python
$UT --gtest_filter='CameraManagerSim.*'
CM_RATE_SECONDS=60 $UT --gtest_also_run_disabled_tests --gtest_filter='*SimFullRate'   # CM-10, build without sanitizers
```

Without `ldc_ground` in `LDC_GROUND_PYTHON` (default `python3`) the tests fail: they do not skip. `CM_KEEP=1` keeps
the temporary directories (products, frame logs, simulator logs, manifests). Each `MEASURE` line of the output is a
figure of the run; `GROUND_CHECK FAIL` lines name each mismatch.
