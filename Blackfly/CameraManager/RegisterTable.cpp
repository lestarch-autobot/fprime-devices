// ======================================================================
// \title  RegisterTable.cpp
// \brief  Lookup and value conversions of the static register table
// ======================================================================
#include "Blackfly/CameraManager/RegisterTable.hpp"

#include <cmath>
#include <cstring>

#include "Fw/Types/Assert.hpp"

namespace Blackfly {
namespace RegisterTable {

namespace {

//! Register value as a number, by the sign of the register
F64 rawToNumber(const Feature& feature, U32 raw) {
    return feature.isSigned ? static_cast<F64>(static_cast<I32>(raw)) : static_cast<F64>(raw);
}

//! Rounded number to a register value, when it fits the register
bool numberToRaw(const Feature& feature, F64 number, U32& raw) {
    const F64 rounded = std::floor(number + 0.5);
    bool fits = false;
    if (feature.isSigned) {
        fits = (rounded >= -2147483648.0) && (rounded <= 2147483647.0);
        if (fits) {
            raw = static_cast<U32>(static_cast<I32>(rounded));
        }
    } else {
        fits = (rounded >= 0.0) && (rounded <= 4294967295.0);
        if (fits) {
            raw = static_cast<U32>(rounded);
        }
    }
    return fits;
}

//! 2 to the power of the fraction-bit count of a fixed-point register
bool fixedPointDivisor(U32 aux, F64& divisor) {
    const bool valid = aux < 32;
    if (valid) {
        divisor = static_cast<F64>(static_cast<U64>(1) << aux);
    }
    return valid;
}

bool flagSet(U8 bit, U32 flags) {
    return (bit != NO_BIT) && (((flags >> bit) & 1u) != 0u);
}

}  // namespace

const Feature* find(const char* name) {
    FW_ASSERT(name != nullptr);
    const Feature* found = nullptr;
    for (U32 i = 0; (i < FEATURE_COUNT) && (found == nullptr); i++) {
        if (std::strcmp(FEATURES[i].name, name) == 0) {
            found = &FEATURES[i];
        }
    }
    return found;
}

bool needsAux(const Feature& feature) {
    return (feature.conversion == Conversion::FIXED_POINT) || (feature.conversion == Conversion::RECIPROCAL) ||
           (feature.conversion == Conversion::DIVIDED);
}

bool toRaw(const Feature& feature, F64 value, U32 aux, U32& raw) {
    bool ok = false;
    if (feature.type == FeatureType::ENUMERATION) {
        if ((value >= 0.0) && (value < static_cast<F64>(feature.entryCount))) {
            raw = ENTRIES[feature.entryOffset + static_cast<U32>(value)].value;
            ok = true;
        }
        return ok;
    }
    if (feature.type == FeatureType::BOOLEAN) {
        raw = (value != 0.0) ? 1u : 0u;
        return true;
    }
    F64 divisor = 1.0;
    switch (feature.conversion) {
        case Conversion::IDENTITY:
            ok = numberToRaw(feature, value, raw);
            break;
        case Conversion::LINEAR:
            ok = (feature.scale != 0.0) && numberToRaw(feature, value / feature.scale, raw);
            break;
        case Conversion::FIXED_POINT:
            ok = fixedPointDivisor(aux, divisor) && (feature.scale != 0.0) &&
                 numberToRaw(feature, value * divisor / feature.scale, raw);
            break;
        case Conversion::RECIPROCAL:
            ok = (value != 0.0) && numberToRaw(feature, feature.scale * static_cast<F64>(aux) / value, raw);
            break;
        case Conversion::DIVIDED:
            ok = (feature.scale != 0.0) && numberToRaw(feature, value * static_cast<F64>(aux) / feature.scale, raw);
            break;
        default:
            break;
    }
    return ok;
}

bool fromRaw(const Feature& feature, U32 raw, U32 aux, F64& value) {
    bool ok = false;
    if (feature.type == FeatureType::ENUMERATION) {
        for (U32 i = 0; (i < feature.entryCount) && (not ok); i++) {
            if (ENTRIES[feature.entryOffset + i].value == raw) {
                value = static_cast<F64>(i);
                ok = true;
            }
        }
        return ok;
    }
    if (feature.type == FeatureType::BOOLEAN) {
        value = (raw != 0u) ? 1.0 : 0.0;
        return true;
    }
    const F64 number = rawToNumber(feature, raw);
    F64 divisor = 1.0;
    switch (feature.conversion) {
        case Conversion::IDENTITY:
            value = number;
            ok = true;
            break;
        case Conversion::LINEAR:
            value = number * feature.scale;
            ok = true;
            break;
        case Conversion::FIXED_POINT:
            ok = fixedPointDivisor(aux, divisor);
            if (ok) {
                value = number * feature.scale / divisor;
            }
            break;
        case Conversion::RECIPROCAL:
            ok = number != 0.0;
            if (ok) {
                value = feature.scale * static_cast<F64>(aux) / number;
            }
            break;
        case Conversion::DIVIDED:
            ok = aux != 0u;
            if (ok) {
                value = number * feature.scale / static_cast<F64>(aux);
            }
            break;
        default:
            break;
    }
    return ok;
}

bool isAvailable(const Feature& feature, U32 flags) {
    // A feature with no available flag is always available
    return (feature.availableBit == NO_BIT) || flagSet(feature.availableBit, flags);
}

bool isImplemented(const Feature& feature, U32 flags) {
    // A feature with no implemented flag is always implemented
    return (feature.implementedBit == NO_BIT) || flagSet(feature.implementedBit, flags);
}

bool isLocked(const Feature& feature, U32 flags) {
    return flagSet(feature.lockedBit, flags);
}

}  // namespace RegisterTable
}  // namespace Blackfly
