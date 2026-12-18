module Blackfly {

  @ State of one camera slot
  enum SlotState {
    DISABLED  @< Slot not enabled: reported by the coordinator only, never by CameraManager
    IDLE      @< Not capturing
    CAPTURING @< Capture sequence running
    FAULTED   @< Capture failed: stays until the next capture start
  } default IDLE

  @ Transport of one slot, chosen at startup
  enum Backend {
    USB3   @< Blackfly camera on USB3 (libusb)
    SOCKET @< Local socket carrying the same USB3 Vision messages
  }

  @ Outcome of one transport call or control exchange
  enum ControlStatus {
    OK           @< Acknowledged with GenCP status SUCCESS
    REFUSED      @< Acknowledged with another GenCP status
    TIMEOUT      @< No acknowledgement within the wait
    MALFORMED    @< Acknowledgement does not match the command
    IO_ERROR     @< Transport error
    DISCONNECTED @< Transport closed by the far end
  }

  @ Step of a capture start
  enum StartStep {
    OPEN       @< Open the transport
    BOOTSTRAP  @< Read the bootstrap registers
    RESET      @< Stop any acquisition left running and reset the stream
    FIXED      @< Write the features fixed by the system
    PARAMETERS @< Write the parameters
    READ_BACK  @< Read the features back
    STREAM     @< Program the stream interface registers
    START      @< Write AcquisitionStart
  }

  @ Identity item checked when a camera is opened
  enum IdentityItem {
    GENCP_VERSION @< GenCP version register
    U3V_VERSION   @< USB3 Vision version register
    MODEL         @< Model name
    DESCRIPTION   @< SHA-1 of the device description in the manifest table
    LIMITS        @< Maximum command or acknowledgement length
  }

  @ Why an image was discarded
  enum DiscardReason {
    LEADER_SIZE    @< Leader width, height or pixel format differ from the read-back values
    PAYLOAD_SIZE   @< Trailer valid payload size differs from PayloadSize
    TRAILER_STATUS @< Trailer status is not success
    BLOCK_ID       @< Trailer block ID differs from the leader's
    CHUNK_DATA     @< Exposure time or gain chunk absent, or chunk layout not readable
  }

  @ Why the stream reader stopped
  enum StreamFault {
    DISCONNECTED @< Transport closed by the far end
    IO_ERROR     @< Transport error
    OUT_OF_STEP  @< A transfer was not the leader or trailer expected
    STALLED      @< A frame was begun and no more data came
  }

  @ What software auto-exposure did for one image
  enum AeAction {
    OFF        @< Software auto-exposure off: image not measured
    IN_BAND    @< Measured value within the band of the target: exposure left alone
    ADJUST     @< Exposure scaled toward the target
    DESATURATE @< Measured value at or above the clip value: exposure divided
    HELD       @< Hold on: image measured, exposure not written
  } default OFF

  @ Part of the image software auto-exposure counts; a width or height of zero is the whole image
  struct AeWindow {
    offsetX: U32 @< First column counted, from the left of the image
    offsetY: U32 @< First row counted, from the top of the image
    width: U32   @< Columns
    height: U32  @< Rows
  }

  @ Slot parameter that is not a camera feature and has a range the component checks
  enum SlotParameter {
    STORAGE_DEPTH
    AE_FRACTION
    AE_TARGET
    AE_BAND
    AE_CLIP
    AE_DESATURATION
    AE_BLACK
    AE_EXPOSURE_MIN
    AE_EXPOSURE_MAX
    AE_WINDOW
    AE_STEP
  }

  @ Entries of a companding table: one for each 12-bit sample value
  constant CompandTableSize = 4096

  @ A companding table: the 8-bit value of each 12-bit sample value
  array CompandTableValues = [CompandTableSize] U8

  @ Copy of the companding table in use, with its CRC-32
  @ Synchronous: the receiver fills the caller's memory and does no file work
  port CompandTableCopy(
    ref table: CompandTableValues @< Receives the 4096 table values; unchanged when none is loaded
    ref loaded: bool              @< Receives whether a table is loaded
    ref crc: U32                  @< Receives the CRC-32 of the 4096 values as bytes in order; 0 when none is loaded
  )

  @ Metadata record of one image product
  struct ImageInfo {
    slot: U8                   @< Camera slot, 0 to MAX_SLOT of CameraManagerCfg.hpp
    sequence: U32              @< Capture sequence number
    imageIndex: U32            @< Index of the image within the sequence, from 0
    captureTime: Fw.TimeValue  @< System time when the image trailer arrived
    width: U32                 @< Image width in pixels
    height: U32                @< Image height in pixels
    offsetX: U32               @< Horizontal offset of the image on the sensor
    offsetY: U32               @< Vertical offset of the image on the sensor
    pixelFormat: PixelFormat   @< Pixel format of the stored pixel data
    pixelFormatCode: U32       @< Pixel format code of the stored pixel data (PFNC)
    blockId: U64               @< Camera block ID of the frame
    cameraTimestamp: U64       @< Camera timestamp of the frame, nanoseconds
    exposureTime: F64          @< Exposure time the camera attached to the image, microseconds
    gain: F64                  @< Gain the camera attached to the image, dB
    aeAction: AeAction         @< What software auto-exposure did for the image
    aeLimited: bool            @< True when the new exposure time was cut to a limit
    measuredValue: U16         @< Measured value of the image, 0 when not measured
    storedBitDepth: U8         @< Bits per stored sample
    tableCrc: U32              @< CRC-32 of the companding table applied, 0 when not companded
    blackLevel: F64            @< Camera black level read back at capture start, percent
    aeBlack: F32               @< Black parameter of software auto-exposure in use for the image
  }

  @ Capture control from the coordinator to one slot
  port CaptureControl(
    start: bool   @< True starts a capture sequence, false stops it
    sequence: U32 @< Capture sequence number (start only)
  )

  @ State of one slot
  port SlotStatus(
    slot: U8             @< Camera slot, 0 to MAX_SLOT of CameraManagerCfg.hpp
    slotState: SlotState @< New state
  )

  @ One image product about to be handed to the data product writer (not yet on disk)
  port ImageStored(
    slot: U8             @< Camera slot, 0 to MAX_SLOT of CameraManagerCfg.hpp
    sequence: U32        @< Capture sequence number
    index: U32           @< Image index within the sequence
    captureTime: Fw.Time @< Capture time: the time tag of the product
    isJpeg: bool         @< False for a RAW product
  )

}
