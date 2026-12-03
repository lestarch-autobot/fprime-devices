"""L2-2 AllParameters of the CameraSimulator component plan (../plan.json); needs the assembled Ldc deployment."""
import pytest

from camsim_sys import STOP_S, TIMEOUT_S, bracket, logs_clean, no_frames, spoken_to, start_accepted


@pytest.mark.req("REQ-CamSim-001", "REQ-CamSim-006", "REQ-CamSim-026")
def test_L2_2(window, send, bench, check, require):
    with window(720, 721):
        require("STD")
        bench.action("restart")
        # CS-A4: the 32 entries of test/int/all_parameters.json the reference camera and the simulator both take, in the
        # file's order; the 37 others are in l2_2_not_sent.json with the reason (kat/test_all_parameters.py holds them equal)
        send("camera1.THROUGHPUT_LIMIT_PRM_SET", [43000001])
        send("camera1.INDICATOR_MODE_PRM_SET", ["ErrorStatus"])
        send("camera1.PIXEL_FORMAT_PRM_SET", ["Mono8"])  # CS-A1: a rendered format of the same frame size
        send("camera1.ADC_BIT_DEPTH_PRM_SET", ["Bit10"])
        send("camera1.BINNING_HORIZONTAL_MODE_PRM_SET", ["Average"])
        send("camera1.BINNING_VERTICAL_MODE_PRM_SET", ["Average"])
        send("camera1.BINNING_HORIZONTAL_PRM_SET", [2])
        send("camera1.BINNING_VERTICAL_PRM_SET", [2])
        send("camera1.REVERSE_X_PRM_SET", [True])
        send("camera1.REVERSE_Y_PRM_SET", [True])
        send("camera1.TEST_PATTERN_PRM_SET", ["SensorTestPattern"])  # CS-A1: the next pattern available at power-up
        send("camera1.SHUTTER_MODE_PRM_SET", ["Global"])  # CS-A1: the only shutter mode available
        send("camera1.EXPOSURE_AUTO_PRM_SET", ["Off"])
        send("camera1.EXPOSURE_TIME_PRM_SET", [998.0])
        send("camera1.TRIGGER_MODE_PRM_SET", ["On"])
        send("camera1.TRIGGER_SOURCE_PRM_SET", ["Line0"])
        send("camera1.TRIGGER_OVERLAP_PRM_SET", ["ReadOut"])
        send("camera1.GAIN_AUTO_PRM_SET", ["Off"])
        send("camera1.GAIN_PRM_SET", [0.0003674682564086914])
        send("camera1.BLACK_LEVEL_PRM_SET", [5.9604644775390625e-06])
        send("camera1.BLACK_LEVEL_CLAMPING_ENABLE_PRM_SET", [False])
        send("camera1.GAMMA_ENABLE_PRM_SET", [False])
        send("camera1.AUTO_EXPOSURE_TARGET_GREY_VALUE_AUTO_PRM_SET", ["Continuous"])
        send("camera1.AUTO_EXPOSURE_LIGHTING_MODE_PRM_SET", ["Backlight"])
        send("camera1.AUTO_EXPOSURE_GAIN_LOWER_LIMIT_PRM_SET", [1.0])
        send("camera1.AUTO_EXPOSURE_GAIN_UPPER_LIMIT_PRM_SET", [1.0])
        send("camera1.AUTO_EXPOSURE_GREY_VALUE_LOWER_LIMIT_PRM_SET", [1.0])
        send("camera1.AUTO_EXPOSURE_GREY_VALUE_UPPER_LIMIT_PRM_SET", [1.0])
        send("camera1.AUTO_EXPOSURE_EV_COMPENSATION_PRM_SET", [1.0])
        send("camera1.AAS_ROI_ENABLE_PRM_SET", [True])
        send("camera1.FRAME_RATE_ENABLE_PRM_SET", [True])
        send("camera1.FRAME_RATE_PRM_SET", [1.7566358641270545])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x002])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(TIMEOUT_S)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.wait(STOP_S)
        bracket(bench)
        bench.action("camsim_logs")
        check("ABS")
        check("simulator log of slot 1: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line", logs_clean([1]))
        check("simulator log of slot 1: one MSG line or more", spoken_to([1]))
        check("simulator log of slot 1: no FRAME and no LEADER line", no_frames(1))
        check("simulator log of slot 1: AcquisitionStart write answered with success", start_accepted(1))
