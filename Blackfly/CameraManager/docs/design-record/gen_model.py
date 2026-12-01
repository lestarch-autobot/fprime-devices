#!/usr/bin/env python3
"""Design-time generator for the camera feature part of the CameraManager model.

Reads the pathfinder's generated register table (JSON, never the vendor XML) and the
feature list below (SSDD Table 1), and writes:
  CameraFeatureTypes.fpp   enumerations of the camera features
  CameraParams.fppi        one parameter per Table 1 feature
  CameraReadBack.fppi      one read-back telemetry channel per Table 1 feature
  docs/design-record/parameter-table.md   the SDD parameter table rows
Usage: gen_model.py <blackfly_regtable.json> <CameraManager directory>
Every feature must be in the register table, writable, of the type given here; the generator
stops otherwise. Enumeration entries are taken from the table.
"""
import json, re, sys

# (feature, parameter, type, unit, default); type "enum:<FPP enum>"; selector variant as Feature[Entry]
F = [
 # link
 ("DeviceLinkThroughputLimit", "THROUGHPUT_LIMIT", "U32", "bytes/s", "500000000"),
 ("DeviceLinkBandwidthReserve", "BANDWIDTH_RESERVE", "F64", "percent", None),
 ("DeviceIndicatorMode", "INDICATOR_MODE", "enum:IndicatorMode", "", None),
 # image format
 ("PixelFormat", "PIXEL_FORMAT", "enum:PixelFormat", "", "PixelFormat.BayerRG8"),
 ("AdcBitDepth", "ADC_BIT_DEPTH", "enum:AdcBitDepth", "", None),
 ("IspEnable", "ISP_ENABLE", "bool", "", None),
 ("BinningHorizontalMode", "BINNING_HORIZONTAL_MODE", "enum:BinningMode", "", None),
 ("BinningVerticalMode", "BINNING_VERTICAL_MODE", "enum:BinningMode", "", None),
 ("BinningHorizontal", "BINNING_HORIZONTAL", "U32", "", None),
 ("BinningVertical", "BINNING_VERTICAL", "U32", "", None),
 ("DecimationHorizontal", "DECIMATION_HORIZONTAL", "U32", "", None),
 ("DecimationVertical", "DECIMATION_VERTICAL", "U32", "", None),
 ("Width", "WIDTH", "U32", "pixels", None),
 ("Height", "HEIGHT", "U32", "pixels", None),
 ("OffsetX", "OFFSET_X", "U32", "pixels", None),
 ("OffsetY", "OFFSET_Y", "U32", "pixels", None),
 ("ReverseX", "REVERSE_X", "bool", "", None),
 ("ReverseY", "REVERSE_Y", "bool", "", None),
 ("TestPattern", "TEST_PATTERN", "enum:TestPattern", "", None),
 # exposure
 ("ExposureMode", "EXPOSURE_MODE", "enum:ExposureMode", "", None),
 ("SensorShutterMode", "SHUTTER_MODE", "enum:ShutterMode", "", None),
 ("ExposureAuto", "EXPOSURE_AUTO", "enum:AutoMode", "", "AutoMode.Off"),
 ("ExposureTime", "EXPOSURE_TIME", "F64", "us", "1000.0"),
 # trigger
 ("TriggerMode", "TRIGGER_MODE", "enum:TriggerMode", "", None),
 ("TriggerSource", "TRIGGER_SOURCE", "enum:TriggerSource", "", None),
 ("TriggerActivation", "TRIGGER_ACTIVATION", "enum:TriggerActivation", "", None),
 ("TriggerOverlap", "TRIGGER_OVERLAP", "enum:TriggerOverlap", "", None),
 ("TriggerDelay", "TRIGGER_DELAY", "F64", "us", None),
 # analog
 ("GainAuto", "GAIN_AUTO", "enum:AutoMode", "", "AutoMode.Off"),
 ("Gain", "GAIN", "F64", "dB", "0.0"),
 ("BlackLevel", "BLACK_LEVEL", "F64", "percent", None),
 ("BlackLevelClampingEnable", "BLACK_LEVEL_CLAMPING_ENABLE", "bool", "", None),
 ("GammaEnable", "GAMMA_ENABLE", "bool", "", None),
 ("Gamma", "GAMMA", "F64", "", None),
 ("BalanceWhiteAuto", "BALANCE_WHITE_AUTO", "enum:AutoMode", "", None),
 ("BalanceRatio[Red]", "BALANCE_RATIO_RED", "F64", "", None),
 ("BalanceRatio[Blue]", "BALANCE_RATIO_BLUE", "F64", "", None),
 # automatic exposure and white balance
 ("AutoExposureTargetGreyValueAuto", "AUTO_EXPOSURE_TARGET_GREY_VALUE_AUTO", "enum:TargetGreyValueAuto", "", None),
 ("AutoExposureTargetGreyValue", "AUTO_EXPOSURE_TARGET_GREY_VALUE", "F64", "percent", None),
 ("AutoExposureLightingMode", "AUTO_EXPOSURE_LIGHTING_MODE", "enum:LightingMode", "", None),
 ("AutoExposureMeteringMode", "AUTO_EXPOSURE_METERING_MODE", "enum:MeteringMode", "", None),
 ("AutoExposureExposureTimeLowerLimit", "AUTO_EXPOSURE_EXPOSURE_TIME_LOWER_LIMIT", "F64", "us", None),
 ("AutoExposureExposureTimeUpperLimit", "AUTO_EXPOSURE_EXPOSURE_TIME_UPPER_LIMIT", "F64", "us", None),
 ("AutoExposureGainLowerLimit", "AUTO_EXPOSURE_GAIN_LOWER_LIMIT", "F64", "dB", None),
 ("AutoExposureGainUpperLimit", "AUTO_EXPOSURE_GAIN_UPPER_LIMIT", "F64", "dB", None),
 ("AutoExposureGreyValueLowerLimit", "AUTO_EXPOSURE_GREY_VALUE_LOWER_LIMIT", "F64", "percent", None),
 ("AutoExposureGreyValueUpperLimit", "AUTO_EXPOSURE_GREY_VALUE_UPPER_LIMIT", "F64", "percent", None),
 ("AutoExposureEVCompensation", "AUTO_EXPOSURE_EV_COMPENSATION", "F64", "", None),
 ("AutoExposureControlLoopDamping", "AUTO_EXPOSURE_CONTROL_LOOP_DAMPING", "F64", "", None),
 ("AutoExposureControlPriority", "AUTO_EXPOSURE_CONTROL_PRIORITY", "enum:ControlPriority", "", None),
 ("AasRoiEnable[Ae]", "AAS_ROI_ENABLE", "bool", "", None),
 ("AasRoiOffsetX[Ae]", "AAS_ROI_OFFSET_X", "U32", "pixels", None),
 ("AasRoiOffsetY[Ae]", "AAS_ROI_OFFSET_Y", "U32", "pixels", None),
 ("AasRoiWidth[Ae]", "AAS_ROI_WIDTH", "U32", "pixels", None),
 ("AasRoiHeight[Ae]", "AAS_ROI_HEIGHT", "U32", "pixels", None),
 ("BalanceWhiteAutoProfile", "BALANCE_WHITE_AUTO_PROFILE", "enum:WhiteBalanceProfile", "", None),
 ("BalanceWhiteAutoDamping", "BALANCE_WHITE_AUTO_DAMPING", "F64", "", None),
 ("BalanceWhiteAutoLowerLimit", "BALANCE_WHITE_AUTO_LOWER_LIMIT", "F64", "", None),
 ("BalanceWhiteAutoUpperLimit", "BALANCE_WHITE_AUTO_UPPER_LIMIT", "F64", "", None),
 ("ExposureActiveMode", "EXPOSURE_ACTIVE_MODE", "enum:ExposureActiveMode", "", None),
 # on-camera image processing
 ("ColorTransformationEnable", "COLOR_TRANSFORMATION_ENABLE", "bool", "", None),
 ("RgbTransformLightSource", "RGB_TRANSFORM_LIGHT_SOURCE", "enum:LightSource", "", None),
 ("SaturationEnable", "SATURATION_ENABLE", "bool", "", None),
 ("Saturation", "SATURATION", "F64", "", None),
 ("SharpeningEnable", "SHARPENING_ENABLE", "bool", "", None),
 ("SharpeningAuto", "SHARPENING_AUTO", "bool", "", None),
 ("Sharpening", "SHARPENING", "F64", "", None),
 ("SharpeningThreshold", "SHARPENING_THRESHOLD", "F64", "", None),
 ("DefectCorrectStaticEnable", "DEFECT_CORRECT_STATIC_ENABLE", "bool", "", None),
 ("DefectCorrectionMode", "DEFECT_CORRECTION_MODE", "enum:DefectCorrectionMode", "", None),
 # rate: written last, its limits depend on everything above
 ("AcquisitionFrameRateEnable", "FRAME_RATE_ENABLE", "bool", "", "true"),
 ("AcquisitionFrameRate", "FRAME_RATE", "F64", "Hz", "1.0"),
]

# enumerations: FPP enum -> table feature to take the entries from
E = {
 "PixelFormat": "PixelFormat", "AdcBitDepth": "AdcBitDepth", "BinningMode": "BinningHorizontalMode",
 "TestPattern": "TestPattern", "ExposureMode": "ExposureMode", "ShutterMode": "SensorShutterMode",
 "AutoMode": "ExposureAuto", "TriggerMode": "TriggerMode", "TriggerSource": "TriggerSource",
 "TriggerActivation": "TriggerActivation", "TriggerOverlap": "TriggerOverlap", "IndicatorMode": "DeviceIndicatorMode",
 "TargetGreyValueAuto": "AutoExposureTargetGreyValueAuto", "LightingMode": "AutoExposureLightingMode",
 "MeteringMode": "AutoExposureMeteringMode", "ControlPriority": "AutoExposureControlPriority",
 "WhiteBalanceProfile": "BalanceWhiteAutoProfile", "ExposureActiveMode": "ExposureActiveMode",
 "LightSource": "RgbTransformLightSource", "DefectCorrectionMode": "DefectCorrectionMode",
}
ENUM_DOC = {"AutoMode": "Automatic mode of exposure, gain or white balance",
            "BinningMode": "How binned pixels are combined"}

def main(table, out):
    feats = {f["name"]: f for f in json.load(open(table))["features"]}
    src = json.load(open(table))["source"]
    lines = ["# GENERATED by docs/design-record/gen_model.py from the register table of device description",
             "# sha256 %s - do not edit." % src["sha256"],
             "# The enumerator names are the entry names of the device description. The numeric value of an",
             "# enumerator is its position, not the register value: the static register table maps one to the other.",
             "", "module Blackfly {", ""]
    for name, s in E.items():
        ents, mark = [e["name"] for e in feats[s]["entries"]], "entries of `%s`" % s
        lines += ["  @ %s (%s)" % (ENUM_DOC.get(name, "Camera feature enumeration"), mark), "  enum %s {" % name]
        lines += ["    %s" % e for e in ents] + ["  }", ""]
    lines += ["}"]
    open(out + "/CameraFeatureTypes.fpp", "w").write("\n".join(lines) + "\n")

    prm, tlm, md = [], [], []
    hdr = "# GENERATED by docs/design-record/gen_model.py - do not edit.\n"
    kinds = {"Enumeration": "enum", "Boolean": "bool", "Float": "F64", "Integer": "U32"}
    for i, (feat, p, t, unit, dflt) in enumerate(F):
        base = re.sub(r"\[.*\]", "", feat)
        assert base in feats, feat
        assert feats[base]["access"] == "RW", feat
        assert kinds[feats[base]["type"]] == t.split(":")[0], feat
        fpp = t.split(":")[1] if t.startswith("enum:") else t
        chan = re.sub(r"\[(\w+)\]", lambda m: "" if m.group(1) == "Ae" else m.group(1), feat)
        u = (" (%s)" % unit) if unit else ""
        d = (" default %s" % dflt) if dflt else ""
        prm += ["@ Camera feature `%s`%s" % (feat, u), "param %s: %s%s id %d" % (p, fpp, d, i), ""]
        tlm += ["@ Read-back of camera feature `%s`%s" % (feat, u), "telemetry %s: %s id %d update on change" % (chan, fpp, 0x40 + i), ""]
        md.append("| `%s` | `%s` | `%s` | %s | %s | `%s` |" % (p, feat, fpp, unit or "—", (dflt.split(".")[-1] if t.startswith("enum:") else dflt) if dflt else "—", chan))
    open(out + "/CameraParams.fppi", "w").write(hdr + "\n" + "\n".join(prm))
    open(out + "/CameraReadBack.fppi", "w").write(hdr + "\n" + "\n".join(tlm))
    open(out + "/docs/design-record/parameter-table.md", "w").write("\n".join(md) + "\n")
    print(len(F), "features;", len(E), "enumerations")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
