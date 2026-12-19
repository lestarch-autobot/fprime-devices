// ======================================================================
// \title  RegisterModel.cpp
// \brief  Register store of the simulated camera: access, range and lock rules
// ======================================================================
#include "Blackfly/CameraSimulator/RegisterModel.hpp"
#include <Fw/Types/Assert.hpp>
#include <cstring>
#include "Blackfly/CameraSimulator/Mascots.hpp"
#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"

namespace Blackfly {
namespace CamSim {

namespace {

// Rate model, fitted to the 06-rate traces. Unit: 1 / RATE_NUMERATOR seconds.
const U64 READOUT_BASE_RAW = 62874;          // read-out time of a frame of no rows
const U64 READOUT_FULL_RG8_RAW = 2358274;    // 5320 x 4600 BayerRG8: 15.74 frames/s
const U64 READOUT_FULL_PACKED_RAW = 3539774; // BayerRG10p, BayerRG12p: 10.49 frames/s
const U64 READOUT_FULL_RG16_RAW = 4721274;   // BayerRG16: 7.86 frames/s
const U64 READOUT_FULL_ISP_RAW = 7490710;    // Mono8, RGB8Packed: 4.96 frames/s
const U64 EXPOSURE_OVERHEAD_RAW = 43972;     // 1.18 ms added to the exposure time
const U64 RAW_PER_MICROSECOND_X1000 = 37125; // RATE_NUMERATOR / 1e6, times 1000
const U64 FRAME_TIME_NUMERATOR = 125000000;  // AcquisitionFrameRate register = this / frames per second
const U32 LOCK_BIT = 28;                     // locked bit of a feature's flags register
const U32 FLAGS_BLOCK_MASK = 0x1Fu;           // a feature block is 32 bytes, flags register first
const U32 EXPOSURE_AUTO_ADDRESS = 0x000C2008u;  // ExposureAuto: 0 is Off
const U32 GAIN_AUTO_ADDRESS = 0x00104008u;      // GainAuto: 0 is Off
const U32 GAIN_FLAGS_ADDRESS = 0x00104800u;     // flags register of Gain
const U32 PRIORITY_FLAGS_ADDRESS = 0x000C2860u; // flags register of AutoExposureControlPriority
const U32 AVAILABLE_BIT = 30;                // available bit of a feature's flags register

U32 loadLe(const U8* bytes, U32 sizeBytes) {
    U32 value = 0;
    for (U32 i = 0; i < sizeBytes; i++) {
        value |= static_cast<U32>(bytes[i]) << (8 * i);
    }
    return value;
}

void storeLe(U8* bytes, U32 value) {
    for (U32 i = 0; i < sizeof(U32); i++) {
        bytes[i] = static_cast<U8>(value >> (8 * i));
    }
}

U64 readoutFullRaw(U32 pixelFormat) {
    switch (pixelFormat) {
        case PIXEL_BAYER_RG8:
            return READOUT_FULL_RG8_RAW;
        case PIXEL_BAYER_RG10P:
        case PIXEL_BAYER_RG12P:
            return READOUT_FULL_PACKED_RAW;
        case PIXEL_BAYER_RG16:
            return READOUT_FULL_RG16_RAW;
        default:
            return READOUT_FULL_ISP_RAW;
    }
}

bool lockedWhileAcquiring(U32 address) {
    return (address == Addr::WIDTH) || (address == Addr::HEIGHT) || (address == Addr::PIXEL_FORMAT) ||
           (address == Addr::TEST_PATTERN) || (address == Addr::ISP_ENABLE) || (address == Addr::ADC_BIT_DEPTH);
}

}  // namespace

RegisterModel::RegisterModel() : m_file(nullptr), m_fileSize(0), m_slot(0), m_acquiring(false), m_periodRaw(1) {
    (void)::memset(this->m_chunkEnabled, 0, sizeof this->m_chunkEnabled);
    FW_ASSERT(POWER_UP_SIZE <= STORE_CAPACITY, static_cast<FwAssertArgType>(POWER_UP_SIZE));
    (void)::memset(this->m_store, 0, sizeof this->m_store);
}

void RegisterModel::init(U32 slot) {
    FW_ASSERT(slot < SLOT_COUNT, static_cast<FwAssertArgType>(slot));
    this->m_slot = slot;
    this->powerUp();
}

void RegisterModel::powerUp() {
    (void)::memcpy(this->m_store, POWER_UP, POWER_UP_SIZE);
    // Serial number unique per slot: 999000NN
    const U32 index = find(SERIAL_NUMBER_ADDRESS);
    FW_ASSERT(index < REG_COUNT);
    U8* const serial = &this->m_store[REG_DEFS[index].powerUpOffset];
    (void)::memset(serial, 0, REG_DEFS[index].lengthBytes);
    (void)::memcpy(serial, "99900000", 8);
    serial[6] = static_cast<U8>('0' + this->m_slot / 10);
    serial[7] = static_cast<U8>('0' + this->m_slot % 10);
    this->m_acquiring = false;
    // Table 12: the image and CRC chunks are enabled at power-up, the others are not
    for (U32 i = 0; i < CHUNK_SELECTOR_COUNT; i++) {
        this->m_chunkEnabled[i] = (i == CHUNK_SELECTOR_IMAGE) || (i == CHUNK_SELECTOR_CRC);
    }
    this->set(Addr::TRANSFER_QUEUE_OVERFLOW_COUNT, 0);
    this->recompute();
}

void RegisterModel::setFile(const U8* bytes, U32 sizeBytes) {
    this->m_file = bytes;
    this->m_fileSize = (bytes == nullptr) ? 0 : sizeBytes;
}

U32 RegisterModel::find(U64 address) {
    U32 low = 0;
    U32 high = REG_COUNT;
    while (low < high) {  // bounded: halves each pass
        const U32 mid = low + (high - low) / 2;
        if (REG_DEFS[mid].address < address) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return ((low < REG_COUNT) && (REG_DEFS[low].address == address)) ? low : REG_COUNT;
}

bool RegisterModel::isUnmodelled(U64 address) const {
    if (find(address) < REG_COUNT) {
        return false;
    }
    return !((this->m_file != nullptr) && (address >= FILE_ADDRESS) && (address < FILE_ADDRESS + this->m_fileSize));
}

GenCpStatus RegisterModel::read(U64 address, U32 count, U8* out, U32& copied) const {
    FW_ASSERT(out != nullptr);
    copied = 0;
    U32 index = find(address);
    const bool inFile = (index == REG_COUNT) && !this->isUnmodelled(address);
    if ((index == REG_COUNT) && !inFile) {
        return STATUS_INVALID_ADDRESS;
    }
    if (count > MAX_COMMAND_BYTES) {
        return STATUS_INVALID_PARAMETER;
    }
    // A count the acknowledgement cannot hold is cut to what fits, as recorded
    const U32 wanted = (count > MAX_READ_BYTES) ? MAX_READ_BYTES : count;
    if (inFile) {
        const U32 offset = static_cast<U32>(address - FILE_ADDRESS);
        if (wanted > this->m_fileSize - offset) {
            return STATUS_INVALID_ADDRESS;
        }
        (void)::memcpy(out, &this->m_file[offset], wanted);
        copied = wanted;
        return STATUS_SUCCESS;
    }
    U64 cursor = address;
    U32 done = 0;
    while (done < wanted) {  // bounded: each pass copies at least one byte
        if ((index >= REG_COUNT) || (REG_DEFS[index].address != cursor)) {
            return STATUS_INVALID_ADDRESS;
        }
        const RegDef& reg = REG_DEFS[index];
        if (reg.access == ACCESS_WO) {
            return STATUS_INVALID_PARAMETER;
        }
        const U32 part = FW_MIN(static_cast<U32>(reg.lengthBytes), wanted - done);
        (void)::memcpy(&out[done], &this->m_store[reg.powerUpOffset], part);
        done += part;
        cursor += reg.lengthBytes;
        index++;
    }
    if ((wanted == 0) && (REG_DEFS[index].access == ACCESS_WO)) {
        return STATUS_INVALID_PARAMETER;
    }
    copied = wanted;
    return STATUS_SUCCESS;
}

GenCpStatus RegisterModel::check(const FeatureDef& feature, U32 address, U32 raw) const {
    if (this->m_acquiring && lockedWhileAcquiring(address)) {
        return STATUS_ACCESS_DENIED;
    }
    if (feature.type == FEATURE_ENUM) {
        for (U32 i = 0; i < feature.enumCount; i++) {
            const EnumDef& entry = ENUM_DEFS[feature.enumOffset + i];
            if (entry.value != raw) {
                continue;
            }
            const bool implemented =
                (entry.implementedAddress == NO_ADDRESS) || (((this->get(entry.implementedAddress) >> entry.implementedBit) & 1u) != 0);
            const bool available =
                (entry.availableAddress == NO_ADDRESS) || (((this->get(entry.availableAddress) >> entry.availableBit) & 1u) != 0);
            const bool rendered = (address != Addr::PIXEL_FORMAT) || (payloadBytes(raw, 1, 1) != 0);
            return (implemented && available && rendered) ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
        }
        return STATUS_INVALID_PARAMETER;
    }
    if (feature.type == FEATURE_BOOL) {
        return (raw <= 1) ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
    }
    if (feature.type != FEATURE_NUMBER) {
        return STATUS_SUCCESS;
    }
    // Compare as 64-bit signed so that signed and unsigned registers share one path
    const auto widen = [&feature](U32 word) -> I64 {
        return (feature.isSigned != 0) ? static_cast<I64>(static_cast<I32>(word)) : static_cast<I64>(word);
    };
    const I64 value = widen(raw);
    I64 low = (feature.minAddress == NO_ADDRESS) ? value : widen(this->get(feature.minAddress));
    I64 high = (feature.maxAddress == NO_ADDRESS) ? value : widen(this->get(feature.maxAddress));
    if (low > high) {  // a period register: its "minimum" feature value is the larger number
        const I64 swap = low;
        low = high;
        high = swap;
    }
    if ((value < low) || (value > high)) {
        return STATUS_INVALID_PARAMETER;
    }
    if (feature.incAddress != NO_ADDRESS) {
        const I64 increment = widen(this->get(feature.incAddress));
        if ((increment > 1) && (((value - low) % increment) != 0)) {
            return STATUS_INVALID_PARAMETER;
        }
    }
    return STATUS_SUCCESS;
}

GenCpStatus RegisterModel::write(U64 address, const U8* data, U32 sizeBytes) {
    FW_ASSERT(data != nullptr);
    FW_ASSERT(sizeBytes <= MAX_COMMAND_BYTES, static_cast<FwAssertArgType>(sizeBytes));
    const U32 first = find(address);
    if (first == REG_COUNT) {
        return STATUS_INVALID_ADDRESS;
    }
    // Pass 1: every register touched exists, is writable and gets a value within its limits
    U32 index = first;
    U64 cursor = address;
    U32 done = 0;
    while (done < sizeBytes) {  // bounded: each pass consumes at least one byte
        if ((index >= REG_COUNT) || (REG_DEFS[index].address != cursor)) {
            return STATUS_INVALID_ADDRESS;
        }
        const RegDef& reg = REG_DEFS[index];
        if (reg.access == ACCESS_RO) {
            return STATUS_WRITE_PROTECT;
        }
        const U32 part = FW_MIN(static_cast<U32>(reg.lengthBytes), sizeBytes - done);
        if ((reg.address >= SIRM_TRANSFER_SIZE_ADDRESS) && (reg.address <= SIRM_FINAL2_SIZE_ADDRESS) &&
            (reg.address != SIRM_TRANSFER_COUNT_ADDRESS)) {
            // A payload transfer is one socket record: no larger than the record limit
            U8 merged[sizeof(U32)];
            (void)::memcpy(merged, &this->m_store[reg.powerUpOffset], sizeof merged);
            (void)::memcpy(merged, &data[done], part);
            if (loadLe(merged, sizeof merged) > MAX_TRANSFER_BYTES) {
                return STATUS_INVALID_PARAMETER;
            }
        }
        if ((reg.address == CHUNK_ENABLE_ADDRESS) && (this->get(CHUNK_SELECTOR_ADDRESS) <= CHUNK_SELECTOR_CRC)) {
            // The image and CRC chunks cannot be switched: ChunkEnable is locked for them
            return STATUS_ACCESS_DENIED;
        }
        if ((reg.feature != NO_FEATURE) && (reg.lengthBytes == sizeof(U32))) {
            U8 merged[sizeof(U32)];
            (void)::memcpy(merged, &this->m_store[reg.powerUpOffset], sizeof merged);
            (void)::memcpy(merged, &data[done], part);
            const GenCpStatus status = this->check(FEATURE_DEFS[reg.feature], reg.address, loadLe(merged, sizeof merged));
            if (status != STATUS_SUCCESS) {
                return status;
            }
        }
        done += part;
        cursor += reg.lengthBytes;
        index++;
    }
    if ((sizeBytes == 0) && (REG_DEFS[first].access == ACCESS_RO)) {
        return STATUS_WRITE_PROTECT;
    }
    // Pass 2: commit
    index = first;
    done = 0;
    while (done < sizeBytes) {  // bounded as pass 1
        const RegDef& reg = REG_DEFS[index];
        const U32 part = FW_MIN(static_cast<U32>(reg.lengthBytes), sizeBytes - done);
        (void)::memcpy(&this->m_store[reg.powerUpOffset], &data[done], part);
        done += part;
        index++;
        // ChunkEnable is one register for every ChunkSelector value: it shows the selected chunk
        const U32 selector = this->get(CHUNK_SELECTOR_ADDRESS);
        if ((reg.address == CHUNK_ENABLE_ADDRESS) && (selector < CHUNK_SELECTOR_COUNT)) {
            this->m_chunkEnabled[selector] = this->get(CHUNK_ENABLE_ADDRESS) != 0;
        }
        if (reg.address == CHUNK_SELECTOR_ADDRESS) {
            this->set(CHUNK_ENABLE_ADDRESS, ((selector < CHUNK_SELECTOR_COUNT) && this->m_chunkEnabled[selector]) ? 1 : 0);
        }
    }
    this->recompute();
    return STATUS_SUCCESS;
}

U32 RegisterModel::get(U32 address) const {
    const U32 index = find(address);
    FW_ASSERT(index < REG_COUNT, static_cast<FwAssertArgType>(address));
    return loadLe(&this->m_store[REG_DEFS[index].powerUpOffset], FW_MIN(static_cast<U32>(REG_DEFS[index].lengthBytes), 4u));
}

void RegisterModel::set(U32 address, U32 value) {
    const U32 index = find(address);
    FW_ASSERT((index < REG_COUNT) && (REG_DEFS[index].lengthBytes >= sizeof(U32)), static_cast<FwAssertArgType>(address));
    storeLe(&this->m_store[REG_DEFS[index].powerUpOffset], value);
}

void RegisterModel::set64(U32 address, U64 value) {
    const U32 index = find(address);
    FW_ASSERT((index < REG_COUNT) && (REG_DEFS[index].lengthBytes == sizeof(U64)), static_cast<FwAssertArgType>(address));
    storeLe(&this->m_store[REG_DEFS[index].powerUpOffset], static_cast<U32>(value));
    storeLe(&this->m_store[REG_DEFS[index].powerUpOffset + sizeof(U32)], static_cast<U32>(value >> 32));
}

void RegisterModel::setAcquiring(bool acquiring) {
    this->m_acquiring = acquiring;
    static const U32 LOCKED[] = {Addr::WIDTH,        Addr::HEIGHT,     Addr::PIXEL_FORMAT,
                                 Addr::TEST_PATTERN, Addr::ISP_ENABLE, Addr::ADC_BIT_DEPTH};
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(LOCKED); i++) {
        // A feature block starts on a 32-byte boundary with its flags register
        const U32 flags = LOCKED[i] & ~FLAGS_BLOCK_MASK;
        if (find(flags) < REG_COUNT) {
            const U32 word = this->get(flags);
            this->set(flags, acquiring ? (word | (1u << LOCK_BIT)) : (word & ~(1u << LOCK_BIT)));
        }
    }
}

U32 RegisterModel::payloadBytes(U32 pixelFormat, U32 width, U32 height) {
    const U64 pixels = static_cast<U64>(width) * height;
    U64 bytes = 0;
    switch (pixelFormat) {
        case PIXEL_MONO8:
        case PIXEL_BAYER_RG8:
            bytes = pixels;
            break;
        case PIXEL_BAYER_RG16:
            bytes = pixels * 2;
            break;
        case PIXEL_BAYER_RG10P:
            bytes = (pixels * 10 + 7) / 8;
            break;
        case PIXEL_BAYER_RG12P:
            bytes = (pixels * 12 + 7) / 8;
            break;
        case PIXEL_RGB8_PACKED:
            bytes = pixels * 3;
            break;
        default:
            bytes = 0;
            break;
    }
    return static_cast<U32>(bytes);
}

bool RegisterModel::chunkEnabled(U32 selector) const {
    return (selector < CHUNK_SELECTOR_COUNT) && this->m_chunkEnabled[selector];
}

U32 RegisterModel::chunkBytes() const {
    U32 bytes = 0;
    if (this->get(CHUNK_MODE_ACTIVE_ADDRESS) != 0) {
        // Image chunk id and length, the CRC chunk, and each of the two chunks that is enabled
        bytes = CHUNK_TAIL_BYTES + (CHUNK_VALUE_BYTES + CHUNK_TAIL_BYTES);
        bytes += this->m_chunkEnabled[CHUNK_SELECTOR_EXPOSURE_TIME] ? (CHUNK_VALUE_BYTES + CHUNK_TAIL_BYTES) : 0;
        bytes += this->m_chunkEnabled[CHUNK_SELECTOR_GAIN] ? (CHUNK_VALUE_BYTES + CHUNK_TAIL_BYTES) : 0;
    }
    return bytes;
}

U32 RegisterModel::blackSample() const {
    // BlackLevel percent = register x 100 / 2^position
    const I64 raw = static_cast<I32>(this->get(BLACK_LEVEL_ADDRESS));
    const U32 position = FW_MIN(this->get(BLACK_LEVEL_POSITION_ADDRESS), 30u);
    const I64 one = static_cast<I64>(1) << position;
    const I64 sample = (raw <= 0) ? 0 : (((raw * 4095) + (one / 2)) / one);
    return static_cast<U32>(FW_MIN(sample, static_cast<I64>(4095)));
}

const char* RegisterModel::featureName(U64 address) {
    const U32 index = find(address);
    const bool feature = (index < REG_COUNT) && (REG_DEFS[index].feature != NO_FEATURE);
    return feature ? FEATURE_DEFS[REG_DEFS[index].feature].name : nullptr;
}

U64 RegisterModel::framePeriodNs() const {
    return (this->m_periodRaw * 1000000000ull) / RATE_NUMERATOR;
}

void RegisterModel::setLocked(U32 flagsAddress, bool locked) {
    const U32 word = this->get(flagsAddress);
    this->set(flagsAddress, locked ? (word | (1u << LOCK_BIT)) : (word & ~(1u << LOCK_BIT)));
}

void RegisterModel::recompute() {
    const U32 width = this->get(Addr::WIDTH);
    const U32 height = this->get(Addr::HEIGHT);
    const U32 format = this->get(Addr::PIXEL_FORMAT);
    this->set(Addr::OFFSETX_MAX, SENSOR_WIDTH_PIXELS - width);
    this->set(Addr::OFFSETY_MAX, SENSOR_HEIGHT_PIXELS - height);
    this->set(Addr::WIDTH_MAX, SENSOR_WIDTH_PIXELS - this->get(Addr::OFFSETX));
    this->set(Addr::HEIGHT_MAX, SENSOR_HEIGHT_PIXELS - this->get(Addr::OFFSETY));
    const U32 payload = payloadBytes(format, width, height) + this->chunkBytes();
    this->set(Addr::PAYLOAD_SIZE, payload);
    // ExposureTime limits follow AdcBitDepth
    const bool eightBit = this->get(Addr::ADC_BIT_DEPTH) == ADC_BIT_DEPTH_BIT8;
    this->set(Addr::EXPOSURE_TIME_MIN, eightBit ? EXPOSURE_MIN_8BIT_US : EXPOSURE_MIN_12BIT_US);
    this->set(Addr::EXPOSURE_TIME_MAX, eightBit ? EXPOSURE_MAX_8BIT_US : EXPOSURE_MAX_12BIT_US);
    this->setLocked(CHUNK_ENABLE_FLAGS_ADDRESS, this->get(CHUNK_SELECTOR_ADDRESS) <= CHUNK_SELECTOR_CRC);
    // Frame period: the largest of read-out, exposure and link throughput
    U64 raw = READOUT_BASE_RAW + ((readoutFullRaw(format) - READOUT_BASE_RAW) * height) / SENSOR_HEIGHT_PIXELS;
    const U64 exposure = (static_cast<U64>(this->get(Addr::EXPOSURE_TIME)) * RAW_PER_MICROSECOND_X1000) / 1000 + EXPOSURE_OVERHEAD_RAW;
    raw = FW_MAX(raw, exposure);
    const U32 limit = this->get(Addr::DEVICE_LINK_THROUGHPUT_LIMIT);
    if (limit > 0) {
        raw = FW_MAX(raw, (static_cast<U64>(payload) * RATE_NUMERATOR) / limit);
    }
    // Shortest frame time the AcquisitionFrameRate register accepts, never above its 1 frame/s end
    const U64 fastest = FW_MIN((raw * FRAME_TIME_NUMERATOR) / RATE_NUMERATOR, FRAME_TIME_NUMERATOR);
    this->set(Addr::ACQUISITION_FRAME_RATE_MAX, static_cast<U32>(fastest));
    if (this->get(Addr::ACQUISITION_FRAME_RATE_ENABLE) != 0) {
        const U64 frameTime = FW_MAX(static_cast<U64>(this->get(Addr::ACQUISITION_FRAME_RATE)), fastest);
        this->set(Addr::ACQUISITION_FRAME_RATE, static_cast<U32>(frameTime));
        raw = FW_MAX(raw, (frameTime * RATE_NUMERATOR) / FRAME_TIME_NUMERATOR);
    } else {
        this->set(Addr::ACQUISITION_FRAME_RATE, static_cast<U32>(fastest));
    }
    this->m_periodRaw = FW_MAX(raw, static_cast<U64>(1));
    // A feature under an automatic mode, and the frame rate while its enable is off, report locked
    this->setLocked(Addr::EXPOSURE_TIME & ~FLAGS_BLOCK_MASK, this->get(EXPOSURE_AUTO_ADDRESS) != 0);
    this->setLocked(GAIN_FLAGS_ADDRESS, this->get(GAIN_AUTO_ADDRESS) != 0);
    this->setLocked(Addr::ACQUISITION_FRAME_RATE & ~FLAGS_BLOCK_MASK, this->get(Addr::ACQUISITION_FRAME_RATE_ENABLE) == 0);
    // AutoExposureControlPriority is available only while exposure and gain are both automatic
    const bool priority = (this->get(EXPOSURE_AUTO_ADDRESS) != 0) && (this->get(GAIN_AUTO_ADDRESS) != 0);
    const U32 priorityFlags = this->get(PRIORITY_FLAGS_ADDRESS);
    this->set(PRIORITY_FLAGS_ADDRESS,
              priority ? (priorityFlags | (1u << AVAILABLE_BIT)) : (priorityFlags & ~(1u << AVAILABLE_BIT)));
    this->set(Addr::ACQUISITION_RESULTING_FRAME_RATE, static_cast<U32>(FW_MIN(this->m_periodRaw, static_cast<U64>(0xFFFFFFFFu))));
}

}  // namespace CamSim
}  // namespace Blackfly
