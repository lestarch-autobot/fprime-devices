module Blackfly {

  @ Size of a camera feature name in an event
  constant FeatureNameSize = 48

  @ Controls one Blackfly S camera, over USB3 or a local socket, and stores its images as RAW data products
  @ One instance per camera slot (0 to MAX_SLOT of CameraManagerCfg.hpp)
  active component CameraManager {

    # ----------------------------------------------------------------------
    # Ports
    # ----------------------------------------------------------------------

    @ Capture start and stop from the coordinator
    async input port captureIn: CaptureControl

    @ Slot state to the coordinator
    output port statusOut: SlotStatus

    @ Notice of an image product, sent before the product
    output port imageStoredOut: ImageStored

    @ Periodic tick at the period given to configure: image timeout, buffer retry,
    @ start-step resend, telemetry
    async input port schedIn: Svc.Sched drop

    @ Health ping
    async input port pingIn: Svc.Ping drop

    @ Health ping reply
    output port pingOut: Svc.Ping

    @ Image buffer request
    product request port productRequestOut

    @ Image buffer response
    async product recv port productRecvIn

    @ Image product to the data product manager
    product send port productSendOut

    @ Return of an image buffer that will not become a product
    output port bufferReturnOut: Fw.BufferSend

    @ Power-on request of the slot, called with HIGH at a capture start with AUTO_POWER on
    output port powerOnOut: Drv.GpioWrite

    @ From the stream reader: one frame was received into the buffer it held
    internal port frameReceived(
      sequence: U32        @< Sequence the frame was read in
      blockId: U64         @< Block ID of the leader
      cameraTimestamp: U64 @< Timestamp of the leader, nanoseconds
      captureTime: Fw.Time @< System time when the trailer arrived
      discard: bool        @< True when the frame failed a check
      reason: DiscardReason @< The failed check
      got: U32             @< Value found
      expected: U32        @< Value expected
      exposureTime: F64    @< Exposure time of the image's chunk data, microseconds
      gain: F64            @< Gain of the image's chunk data, dB
      measured: bool       @< True when the reader measured the image for software auto-exposure
      measuredValue: U16   @< Measured value, 0 when not measured
    ) block

    @ To itself: run the next slice of a capture start
    internal port startStep(
      sequence: U32 @< Sequence of the capture start
    ) hook

    @ From the stream reader: frames were read with no buffer to hold them
    internal port framesDropped(
      count: U32 @< Frames dropped since the last report
    ) drop

    @ From the stream reader: the stream ended
    internal port streamFailed(
      sequence: U32      @< Sequence the stream was read in
      fault: StreamFault @< Why
    ) block

    command recv port cmdIn
    command reg port cmdRegOut
    command resp port cmdResponseOut
    event port eventOut
    text event port textEventOut
    telemetry port tlmOut
    time get port timeGetOut
    param get port prmGetOut
    param set port prmSetOut

    # ----------------------------------------------------------------------
    # Commands
    # ----------------------------------------------------------------------

    @ Write the control trace to a file in the trace directory
    async command DUMP_CONTROL_TRACE opcode 0 hook

    # ----------------------------------------------------------------------
    # Events
    # ----------------------------------------------------------------------

    @ Capture sequence running
    event CaptureStarted(
      sequence: U32    @< Capture sequence number
      payloadSize: U32 @< Bytes per image
      frameRate: F64   @< Camera's resulting frame rate, Hz
    ) severity activity high id 0 \
      format "Capture sequence {} started: {} bytes per image at {} Hz"

    @ Capture sequence ended by a stop request
    event CaptureStopped(
      sequence: U32  @< Capture sequence number
      stored: U32    @< Images handed to the store
      dropped: U32   @< Images dropped
      discarded: U32 @< Images discarded
    ) severity activity high id 1 \
      format "Capture sequence {} stopped: {} images stored, {} dropped, {} discarded"

    @ Capture start request while capturing
    event CaptureStartIgnored(
      sequence: U32 @< Sequence number of the ignored request
      running: U32  @< Sequence number running
    ) severity warning low id 2 \
      format "Capture start for sequence {} ignored: sequence {} is running"

    @ The transport could not be opened
    event CameraOpenFailed(
      backend: Backend      @< Transport
      status: ControlStatus @< Outcome
    ) severity warning high id 3 \
      format "Camera open failed on {}: {}"

    @ The camera is not the one the register table was generated for
    event CameraIdentityMismatch(
      item: IdentityItem @< Item that differs
    ) severity warning high id 4 \
      format "Camera identity mismatch: {}"

    @ A control exchange of the capture start failed
    event ControlFailed(
      step: StartStep       @< Step of the capture start
      address: U32          @< Register address
      status: ControlStatus @< Outcome
      gencpStatus: U16      @< GenCP status of the acknowledgement, 0 when there was none
    ) severity warning high id 5 \
      format "Control exchange failed in step {} at address {x}: {}, GenCP status {x}"

    @ The camera refused a parameter value
    event ParameterRefused(
      feature: string size FeatureNameSize @< Camera feature
      status: ControlStatus                @< Outcome
      gencpStatus: U16                     @< GenCP status of the acknowledgement, 0 when there was none
    ) severity warning high id 6 \
      format "Camera refused parameter {}: {}, GenCP status {x}"

    @ A parameter was not written because the camera reports its feature locked or unavailable
    event ParameterLocked(
      feature: string size FeatureNameSize @< Camera feature
    ) severity warning low id 7 \
      format "Parameter {} not written: feature locked or unavailable"

    @ AcquisitionStart was not acknowledged with success in time
    event CaptureStartNotAcknowledged(
      status: ControlStatus @< Outcome
      gencpStatus: U16      @< GenCP status of the acknowledgement, 0 when there was none
      timeoutMs: U32        @< ACK_TIMEOUT in use
    ) severity warning high id 8 \
      format "Capture start not acknowledged: {}, GenCP status {x}, timeout {} ms"

    @ No image arrived for the image timeout while capturing
    event ImageTimeout(
      timeoutMs: U32 @< IMAGE_TIMEOUT in use
      stored: U32    @< Images handed to the store in this sequence
    ) severity warning high id 9 \
      format "No image for {} ms after {} images"

    @ The transport disconnected while capturing
    event CameraDisconnected(
      backend: Backend @< Transport
    ) severity warning high id 10 \
      format "Camera disconnected on {}"

    @ The stream failed while capturing
    event StreamFailed(
      fault: StreamFault @< Why
    ) severity warning high id 11 \
      format "Image stream failed: {}"

    @ AcquisitionStop was not acknowledged with success
    event CaptureStopFailed(
      status: ControlStatus @< Outcome
      gencpStatus: U16      @< GenCP status of the acknowledgement, 0 when there was none
    ) severity warning high id 12 \
      format "Capture stop failed: {}, GenCP status {x}"

    @ An image failed a check and was discarded
    event ImageDiscarded(
      blockId: U64          @< Camera block ID
      reason: DiscardReason @< The failed check
      got: U32              @< Value found
      expected: U32         @< Value expected
    ) severity warning low id 13 \
      format "Image block {} discarded: {} is {}, expected {}" throttle 10

    @ Images arrived with no buffer to store them
    event ImagesDroppedNoBuffer(
      count: U32 @< Images dropped since the last report
    ) severity warning low id 14 \
      format "{} images dropped: no buffer" throttle 10

    @ A read-back value has no entry in the register table
    event ReadBackUnknown(
      feature: string size FeatureNameSize @< Camera feature
      raw: U32                             @< Register value
    ) severity warning low id 15 \
      format "Read-back of {} has unknown value {}"

    @ The control trace was written
    event ControlTraceDumped(
      fileName: string size FileNameStringSize @< File written
      entries: U32                             @< Exchanges written
    ) severity activity high id 16 \
      format "Control trace written to {}: {} exchanges"

    @ The control trace could not be written
    event ControlTraceDumpFailed(
      fileName: string size FileNameStringSize @< File
      status: I32                              @< Os::File status
    ) severity warning high id 17 \
      format "Control trace not written to {}: file status {}"

    @ A capture stop request arrived while not capturing
    event CaptureStopIgnored(
      slotState: SlotState @< State when the request arrived
    ) severity activity low id 18 \
      format "Capture stop ignored in state {}"

    @ The image the camera will send is larger than the largest image configured
    event PayloadTooLarge(
      payloadSize: U32 @< Bytes per image read back from the camera
      maxPayload: U32  @< Largest image configured
    ) severity warning high id 19 \
      format "Image of {} bytes exceeds the largest image of {} bytes"

    @ A capture stop request ended a capture start that was running
    event CaptureStartAbandoned(
      sequence: U32 @< Capture sequence number
    ) severity activity high id 20 \
      format "Capture start of sequence {} abandoned by a stop request"

    @ A capture start with software auto-exposure on read back a pixel format that is not a 12-bit format
    event SoftwareAeFormat(
      pixelFormat: PixelFormat @< Pixel format read back
    ) severity warning high id 22 \
      format "Software auto-exposure on with pixel format {}: not a 12-bit format"

    @ The camera does not have a feature the system fixes
    event FixedFeatureUnavailable(
      feature: string size FeatureNameSize @< Camera feature
    ) severity warning high id 23 \
      format "Fixed feature {} unavailable on the camera"

    @ A slot parameter value outside its range was ignored; the value in use stays
    event SlotParameterIgnored(
      parameter: SlotParameter @< Parameter
      value: F64               @< Value ignored; for AE_WINDOW the first member outside the image
    ) severity warning low id 24 \
      format "Parameter {} value {} outside its range: ignored"

    @ The metering window does not lie inside the image at a capture start: the whole image is counted
    event AeWindowOutsideImage(
      window: AeWindow @< Window in use
      width: U32       @< Image width read back
      height: U32      @< Image height read back
    ) severity warning low id 25 \
      format "Metering window {} outside the image of {} x {}: whole image counted"

    @ An exposure write of software auto-exposure failed; raised once per sequence
    event AeExposureWriteFailed(
      exposureTime: F64     @< Exposure time written, microseconds
      status: ControlStatus @< Outcome
      gencpStatus: U16      @< GenCP status of the acknowledgement, 0 when there was none
    ) severity warning low id 26 \
      format "Exposure write of {} us failed: {}, GenCP status {x}"

    @ The power-on request of a capture start was not answered with OP_OK; the wait for the camera goes on
    event PowerOnRequestFailed(
      status: Drv.GpioStatus @< Status the power-on port returned
    ) severity warning high id 27 \
      format "Power-on request not answered with OP_OK: {}"

    @ First failed try of a capture start with AUTO_POWER on and a wait above 0: the start looks for the camera again
    event CameraPowerWait(
      sequence: U32 @< Capture sequence number
      waitS: U32    @< Longest time the start looks for the camera, seconds
    ) severity activity high id 28 \
      format "Capture start of sequence {}: no camera yet, looking for up to {} s"

    @ Images of this capture were discarded because their chunk data lack a readable exposure time or gain
    event ChunkDataMissing(
      slot: U8      @< Camera slot
      sequence: U32 @< Capture sequence number
      count: U32    @< Images of the sequence discarded for their chunk data so far
    ) severity warning high id 29 \
      format "Slot {}, sequence {}: {} images discarded, no readable exposure time or gain chunk" throttle 10

    # ----------------------------------------------------------------------
    # Telemetry
    # ----------------------------------------------------------------------

    @ Slot state
    telemetry State: SlotState id 0 update on change

    @ Transport chosen at startup
    telemetry SlotBackend: Backend id 1 update on change

    @ Capture sequence number, current or last
    telemetry Sequence: U32 id 2 update on change

    @ Images handed to the store in the current or last sequence
    telemetry ImagesStored: U32 id 3 update on change

    @ Images dropped for lack of a buffer since startup
    telemetry ImagesDropped: U32 id 4 update on change

    @ Images discarded by a size or status check since startup
    telemetry ImagesDiscarded: U32 id 5 update on change

    @ Frames the camera did not deliver (gaps in the block ID) since startup
    telemetry CameraFramesMissed: U32 id 6 update on change

    @ Parameters not written at the last capture start because the feature was locked or unavailable
    telemetry ParametersLocked: U32 id 7 update on change

    @ Bytes per image read back at the last capture start
    telemetry PayloadSize: U32 id 8 update on change

    @ Camera feature `AcquisitionResultingFrameRate` read back at the last capture start (Hz)
    telemetry ResultingFrameRate: F64 id 9 update on change

    @ Serial number of the camera opened
    telemetry CameraSerial: U32 id 10 update on change

    @ Control exchanges held in the control trace
    telemetry ControlTraceEntries: U32 id 11 update on change

    @ Measured value of the last image measured by software auto-exposure
    telemetry AeMeasuredValue: U16 id 12 update on change

    @ Software auto-exposure action for the last image handed to storage
    telemetry AeLastAction: AeAction id 13 update on change

    @ Limited flag of the last software auto-exposure action
    telemetry AeLimited: bool id 14 update on change

    @ Exposure time last written by software auto-exposure (us); 0 until the first write of a sequence
    telemetry AeExposureWritten: F64 id 15 update on change

    @ Exposure writes of software auto-exposure refused or not acknowledged since startup
    telemetry AeWritesFailed: U32 id 16 update on change

    @ Value in use of parameter AE_FRACTION
    telemetry AeFraction: F32 id 19 update on change

    @ Value in use of parameter AE_TARGET
    telemetry AeTarget: F32 id 20 update on change

    @ Value in use of parameter AE_BAND
    telemetry AeBand: F32 id 21 update on change

    @ Value in use of parameter AE_CLIP
    telemetry AeClip: U16 id 22 update on change

    @ Value in use of parameter AE_DESATURATION
    telemetry AeDesaturation: F32 id 23 update on change

    @ Value in use of parameter AE_BLACK
    telemetry AeBlack: F32 id 24 update on change

    @ Value in use of parameter AE_EXPOSURE_MIN (us)
    telemetry AeExposureMin: F64 id 25 update on change

    @ Value in use of parameter AE_EXPOSURE_MAX (us)
    telemetry AeExposureMax: F64 id 26 update on change

    @ Value in use of parameter AE_WINDOW
    telemetry AeWindowInUse: AeWindow id 27 update on change

    @ Value in use of parameter AE_STEP
    telemetry AeStep: U32 id 28 update on change

    @ Exposure time the camera attached to the last image handed to storage (us)
    telemetry AeImageExposure: F64 id 29 update on change

    @ Value in use of parameter AE_HOLD
    telemetry AeHold: Fw.On id 30 update on change

    @ Value in use of parameter AUTO_POWER: the one the next capture start takes
    telemetry AutoPower: Fw.On id 31 update on change

    @ Value in use of parameter POWER_ON_WAIT: the one the next capture start takes (s)
    telemetry PowerOnWait: U32 id 32 update on change

    include "CameraReadBack.fppi"

    # ----------------------------------------------------------------------
    # Parameters
    # ----------------------------------------------------------------------

    include "CameraParams.fppi"

    @ Time allowed for the camera to acknowledge one control command (ms)
    param ACK_TIMEOUT: U32 default 1000 id 0x80

    @ Time allowed between images while capturing (ms)
    param IMAGE_TIMEOUT: U32 default 5000 id 0x81

    @ Software auto-exposure, applied at capture start
    param SOFTWARE_AE: Fw.On default Fw.On.OFF id 0x83

    @ Software auto-exposure: share of the counted samples at or above the measured value
    param AE_FRACTION: F32 default 0.01 id 0x84

    @ Software auto-exposure: sample value the measured value is driven to
    param AE_TARGET: F32 default 3693.5 id 0x85

    @ Software auto-exposure: share of the target within which the exposure is left alone
    param AE_BAND: F32 default 0.05 id 0x86

    @ Software auto-exposure: measured value at or above which the image counts as saturated
    param AE_CLIP: U16 default 4095 id 0x87

    @ Software auto-exposure: divisor of the exposure time after a saturated image
    param AE_DESATURATION: F32 default 10.0 id 0x88

    @ Software auto-exposure: sample value of a dark image
    param AE_BLACK: F32 default 20.0 id 0x89

    @ Software auto-exposure: least exposure time written (us); below the camera's minimum, the camera's minimum
    param AE_EXPOSURE_MIN: F64 default 0.0 id 0x8A

    @ Software auto-exposure: greatest exposure time written (us)
    param AE_EXPOSURE_MAX: F64 default 100000.0 id 0x8B

    @ Software auto-exposure: part of the image counted; zero width or height is the whole image
    param AE_WINDOW: AeWindow default { offsetX = 0, offsetY = 0, width = 0, height = 0 } id 0x8C

    @ Software auto-exposure: step between counted samples along rows and columns; odd
    param AE_STEP: U32 default 1 id 0x8D

    @ Software auto-exposure: on, images are measured and no exposure time is written
    param AE_HOLD: Fw.On default Fw.On.OFF id 0x8E

    @ Auto power: on, each capture start requests power on for the slot and waits for the camera
    param AUTO_POWER: Fw.On default Fw.On.OFF id 0x8F

    @ Longest time a capture start with AUTO_POWER on looks for a camera that does not answer (s), 0 to 60
    param POWER_ON_WAIT: U32 default 10 id 0x90

    # ----------------------------------------------------------------------
    # Data products
    # ----------------------------------------------------------------------

    @ One RAW image
    product container Image id 0 default priority 10

    @ Image metadata
    product record Info: ImageInfo id 0

    @ Pixel data as the camera sent it; no chunk data
    product record Pixels: U8 array id 1

  }

}
