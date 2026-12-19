// ======================================================================
// \title  RegisterTable.hpp
// \brief  Static register table of the camera and its value conversions
// ======================================================================
#ifndef BLACKFLY_REGISTERTABLE_HPP
#define BLACKFLY_REGISTERTABLE_HPP

#include "Fw/FPrimeBasicTypes.hpp"

namespace Blackfly {
namespace RegisterTable {

static constexpr U32 NO_ADDRESS = 0xFFFFFFFFu;  //!< no such register
static constexpr U8 NO_BIT = 0xFFu;             //!< no such flag

enum class FeatureType : U8 { INTEGER, FLOAT, ENUMERATION, BOOLEAN, COMMAND, STRING };

enum class Conversion : U8 {
    IDENTITY,     //!< value = raw
    LINEAR,       //!< value = raw * scale
    FIXED_POINT,  //!< value = raw * scale / 2^reg(auxAddress)
    RECIPROCAL,   //!< value = scale * reg(auxAddress) / raw
    DIVIDED,      //!< value = raw * scale / reg(auxAddress)
    UNSUPPORTED   //!< not converted by this component
};

//! One camera feature
struct Feature {
    const char* name;      //!< feature name of the device description
    FeatureType type;      //!< kind of value
    bool writable;         //!< whether the value register may be written
    U32 address;           //!< value register
    U8 length;             //!< bytes of the value register
    bool isSigned;         //!< whether the register value is signed
    Conversion conversion; //!< register value to feature value
    U32 auxAddress;        //!< second register of the conversion
    F64 scale;             //!< constant of the conversion
    U32 flagsAddress;      //!< register of the flags below
    U8 implementedBit;     //!< flag bit, or NO_BIT
    U8 availableBit;       //!< flag bit, or NO_BIT
    U8 lockedBit;          //!< flag bit, or NO_BIT
    U32 commandValue;      //!< value that executes a command feature
    U16 entryOffset;       //!< first enumeration entry in ENTRIES
    U8 entryCount;         //!< number of enumeration entries
};

//! One enumeration entry
struct EnumEntry {
    const char* name;  //!< entry name
    U32 value;         //!< register value
};

extern const EnumEntry ENTRIES[];
extern const U32 ENTRY_COUNT;
extern const Feature FEATURES[];
extern const U32 FEATURE_COUNT;
extern const Feature PARAMETERS[];  //!< camera parameters in parameter id order, selector variants resolved
extern const U32 PARAMETER_COUNT;
extern const U8 WRITE_ORDER[];             //!< positions in PARAMETERS in the order a capture start writes them
extern const U32 WRITE_ROWS_BEFORE_LUT;    //!< rows of WRITE_ORDER written before the fixed row LUTEnable
extern const U32 WRITE_ROWS_BEFORE_CHUNK;  //!< rows of WRITE_ORDER written before the fixed chunk rows
extern const U32 EXPOSURE_AUTO_PARAMETER;  //!< position of ExposureAuto in PARAMETERS
extern const U32 GAIN_AUTO_PARAMETER;      //!< position of GainAuto in PARAMETERS
extern const U32 FRAME_RATE_PARAMETER;     //!< position of AcquisitionFrameRate in PARAMETERS
extern const U32 FRAME_RATE_ENABLE_PARAMETER;  //!< position of AcquisitionFrameRateEnable in PARAMETERS
extern const U32 BLACK_LEVEL_PARAMETER;        //!< position of BlackLevel in PARAMETERS
extern const U32 EXPOSURE_TIME_MIN_ADDRESS;    //!< register of the least ExposureTime the camera takes
extern const U32 EXPOSURE_TIME_MAX_ADDRESS;    //!< register of the greatest

//! Find a feature by name; nullptr when the table has none
const Feature* find(const char* name);

//! Whether the conversion reads a second register
bool needsAux(const Feature& feature);

//! Feature value to register value. For an enumeration the value is the entry position.
//! \return false when the value has no register value (bad entry, zero divisor, out of range)
bool toRaw(const Feature& feature, F64 value, U32 aux, U32& raw);

//! Register value to feature value. For an enumeration the value is the entry position.
//! \return false when the register value has no feature value (unknown entry, zero divisor)
bool fromRaw(const Feature& feature, U32 raw, U32 aux, F64& value);

//! Whether the flag register value reports the feature available
bool isAvailable(const Feature& feature, U32 flags);

//! Whether the flag register value reports the feature implemented
bool isImplemented(const Feature& feature, U32 flags);

//! Whether the flag register value reports the feature locked
bool isLocked(const Feature& feature, U32 flags);

}  // namespace RegisterTable
}  // namespace Blackfly

#endif
