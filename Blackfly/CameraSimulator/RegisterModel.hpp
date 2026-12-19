// ======================================================================
// \title  RegisterModel.hpp
// \brief  Register store of the simulated camera: access, range and lock rules
// ======================================================================
#ifndef BLACKFLY_CAMSIM_REGISTER_MODEL_HPP
#define BLACKFLY_CAMSIM_REGISTER_MODEL_HPP

#include "Blackfly/CameraSimulator/RegisterTable.hpp"

namespace Blackfly {
namespace CamSim {

//! GenCP acknowledge statuses the reference camera uses
enum GenCpStatus : U16 {
    STATUS_SUCCESS = 0x0000,
    STATUS_INVALID_PARAMETER = 0x8002,
    STATUS_INVALID_ADDRESS = 0x8003,
    STATUS_WRITE_PROTECT = 0x8004,
    STATUS_ACCESS_DENIED = 0x8006,
    STATUS_BUSY = 0x8007
};

//! Pixel format codes the renderer supports
enum PixelFormatCode : U32 {
    PIXEL_MONO8 = 0x01080001u,
    PIXEL_BAYER_RG8 = 0x01080009u,
    PIXEL_BAYER_RG16 = 0x0110002Fu,
    PIXEL_BAYER_RG10P = 0x010A0058u,
    PIXEL_BAYER_RG12P = 0x010C0059u,
    PIXEL_RGB8_PACKED = 0x02180014u
};

static const U32 SENSOR_WIDTH_PIXELS = 5320;
static const U32 SENSOR_HEIGHT_PIXELS = 4600;
static const U32 MAX_READ_BYTES = 1012;        //!< largest READMEM count that fits an acknowledgement
static const U32 MAX_COMMAND_BYTES = 1024;     //!< maximum command and acknowledgement length
static const U32 FILE_ADDRESS = 0x60000000u;   //!< address of the device description file
static const U32 FILE_SIZE_BYTES = 67623;      //!< size the manifest entry declares
static const U32 SIRM_CONTROL_ADDRESS = 0x00020004u;
static const U32 SIRM_TRANSFER_SIZE_ADDRESS = 0x0002001Cu;
static const U32 SIRM_TRANSFER_COUNT_ADDRESS = 0x00020020u;
static const U32 SIRM_FINAL1_SIZE_ADDRESS = 0x00020024u;
static const U32 SIRM_FINAL2_SIZE_ADDRESS = 0x00020028u;
static const U32 MAX_TRANSFER_BYTES = 1048576;  //!< largest payload transfer: one socket record
static const U32 TIMESTAMP_LATCH_ADDRESS = 0x000001F8u;
static const U32 TIMESTAMP_LATCH_VALUE_ADDRESS = 0x000001F0u;
static const U32 SERIAL_NUMBER_ADDRESS = 0x00000144u;
static const U32 CHUNK_MODE_ACTIVE_ADDRESS = 0x00150004u;
static const U32 CHUNK_ENABLE_FLAGS_ADDRESS = 0x00150020u;
static const U32 CHUNK_ENABLE_ADDRESS = 0x00150024u;
static const U32 CHUNK_SELECTOR_ADDRESS = 0x00150048u;
static const U32 GAIN_ADDRESS = 0x00104804u;
static const U32 BLACK_LEVEL_ADDRESS = 0x00106804u;
static const U32 BLACK_LEVEL_POSITION_ADDRESS = 0x00106814u;
static const U32 CHUNK_SELECTOR_COUNT = 16;    //!< ChunkSelector values are below this
static const U32 CHUNK_SELECTOR_IMAGE = 0;
static const U32 CHUNK_SELECTOR_CRC = 1;
static const U32 CHUNK_SELECTOR_EXPOSURE_TIME = 7;
static const U32 CHUNK_SELECTOR_GAIN = 8;
static const U32 CHUNK_TAIL_BYTES = 8;         //!< id and length after the data of a chunk
static const U32 CHUNK_VALUE_BYTES = 4;        //!< data of the exposure time, gain and CRC chunks
static const U32 CHUNK_BYTES_MAX = 44;         //!< most bytes after the image: Table 12 with both chunks enabled
static const U32 ADC_BIT_DEPTH_BIT8 = 0;
static const U32 EXPOSURE_MIN_8BIT_US = 16;    //!< ExposureTime limits of the reference camera (REQ-CamSim-054)
static const U32 EXPOSURE_MAX_8BIT_US = 30000003;
static const U32 EXPOSURE_MIN_12BIT_US = 23;
static const U32 EXPOSURE_MAX_12BIT_US = 30000010;
static const U32 RATE_NUMERATOR = 37125000u;   //!< resulting-frame-rate register = numerator / frames per second

class RegisterModel {
  public:
    RegisterModel();

    //! Set the slot (serial number) and load power-up values
    void init(U32 slot);

    //! Return every register to its power-up value
    void powerUp();

    //! Serve the device description file from these bytes (not owned); nullptr for none
    void setFile(const U8* bytes, U32 sizeBytes);

    //! READMEM. \return status; on success `copied` bytes are in `out` (at most MAX_READ_BYTES)
    GenCpStatus read(U64 address, U32 count, U8* out, U32& copied) const;

    //! WRITEMEM. A refused write changes nothing.
    GenCpStatus write(U64 address, const U8* data, U32 sizeBytes);

    //! True when `address` is neither a register nor inside the served file
    bool isUnmodelled(U64 address) const;

    //! Value of a 4-byte register that exists
    U32 get(U32 address) const;

    //! Set a 4-byte register that exists, without access checks (the device's own update)
    void set(U32 address, U32 value);

    //! Set an 8-byte register that exists
    void set64(U32 address, U64 value);

    //! Lock or unlock the registers that are refused while acquiring
    void setAcquiring(bool acquiring);

    //! Frame period of the rate model, nanoseconds
    U64 framePeriodNs() const;

    //! Bytes of one frame for a format and size; 0 for a format that is not rendered
    static U32 payloadBytes(U32 pixelFormat, U32 width, U32 height);

    //! Whether the chunk of a ChunkSelector value is enabled
    bool chunkEnabled(U32 selector) const;

    //! Bytes after the image in a payload: 0 with chunk mode off
    U32 chunkBytes() const;

    //! Black level as a 12-bit sample value: 4095 x BlackLevel percent / 100, rounded
    U32 blackSample() const;

    //! Name of the feature whose value register is at `address`, or nullptr
    static const char* featureName(U64 address);

    //! Bytes of the store (for tests that compare the whole state)
    const U8* storeBytes() const { return this->m_store; }
    U32 storeSize() const { return POWER_UP_SIZE; }

    static const U32 STORE_CAPACITY = 4096;

  private:
    //! Index of the register that starts at `address`, or REG_COUNT
    static U32 find(U64 address);
    //! Check one feature value against its current limits
    GenCpStatus check(const FeatureDef& feature, U32 address, U32 raw) const;
    //! Recompute dependent limits, PayloadSize, the frame-rate registers and the locks that follow a mode
    void recompute();
    //! Set or clear the locked flag of the feature whose flags register is at `flagsAddress`
    void setLocked(U32 flagsAddress, bool locked);

    U8 m_store[STORE_CAPACITY];
    const U8* m_file;
    U32 m_fileSize;
    U32 m_slot;
    bool m_acquiring;
    U64 m_periodRaw;
    bool m_chunkEnabled[CHUNK_SELECTOR_COUNT];  //!< ChunkEnable of each ChunkSelector value
};

}  // namespace CamSim
}  // namespace Blackfly

#endif
