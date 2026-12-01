// ======================================================================
// \title  RegisterTable.hpp
// \brief  Layout of the generated register table of the simulated camera
// ======================================================================
#ifndef BLACKFLY_CAMSIM_REGISTER_TABLE_HPP
#define BLACKFLY_CAMSIM_REGISTER_TABLE_HPP

#include <Fw/FPrimeBasicTypes.hpp>

namespace Blackfly {
namespace CamSim {

enum RegAccess : U8 { ACCESS_RO = 0, ACCESS_RW = 1, ACCESS_WO = 2 };
enum FeatureType : U8 { FEATURE_NUMBER = 0, FEATURE_ENUM = 1, FEATURE_BOOL = 2, FEATURE_COMMAND = 3, FEATURE_STRING = 4 };

static const U32 NO_ADDRESS = 0xFFFFFFFFu;
static const U16 NO_FEATURE = 0xFFFFu;

//! One register: a run of bytes at an address
struct RegDef {
    U32 address;
    U16 lengthBytes;
    U8 access;         //!< RegAccess
    U16 feature;       //!< index into FEATURE_DEFS when this is a feature's value register
    U32 powerUpOffset; //!< offset of the power-up bytes in POWER_UP
};

//! One feature whose value register is checked on write
struct FeatureDef {
    const char* name;
    U8 type;      //!< FeatureType
    U8 isSigned;
    U32 minAddress;
    U32 maxAddress;
    U32 incAddress;
    U16 enumOffset;
    U16 enumCount;
};

//! One enumeration entry with the bits that say it is implemented and available
struct EnumDef {
    U32 value;
    U32 implementedAddress;
    U8 implementedBit;
    U32 availableAddress;
    U8 availableBit;
};

extern const RegDef REG_DEFS[];
extern const U32 REG_COUNT;
extern const FeatureDef FEATURE_DEFS[];
extern const U32 FEATURE_COUNT;
extern const EnumDef ENUM_DEFS[];
extern const U32 ENUM_COUNT;
extern const U8 POWER_UP[];
extern const U32 POWER_UP_SIZE;

}  // namespace CamSim
}  // namespace Blackfly

#endif
