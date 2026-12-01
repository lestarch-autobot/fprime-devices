// ======================================================================
// \title  StreamFraming.cpp
// \brief  USB3 Vision stream leader, trailer and transfer sizes
// ======================================================================
#include "Blackfly/CameraManager/StreamFraming.hpp"

#include "Blackfly/CameraManager/GenCpControl.hpp"
#include "Fw/Types/Assert.hpp"

namespace Blackfly {
namespace StreamFraming {

bool parseLeader(const U8* bytes, U32 length, Leader& leader) {
    FW_ASSERT(bytes != nullptr);
    const bool valid = (length >= LEADER_MIN_SIZE) && (GenCpControl::getU32(&bytes[0]) == LEADER_MAGIC);
    if (valid) {
        leader.blockId = GenCpControl::getU64(&bytes[8]);
        leader.timestamp = GenCpControl::getU64(&bytes[20]);
        leader.pixelFormat = GenCpControl::getU32(&bytes[28]);
        leader.width = GenCpControl::getU32(&bytes[32]);
        leader.height = GenCpControl::getU32(&bytes[36]);
        leader.offsetX = GenCpControl::getU32(&bytes[40]);
        leader.offsetY = GenCpControl::getU32(&bytes[44]);
    }
    return valid;
}

bool parseTrailer(const U8* bytes, U32 length, Trailer& trailer) {
    FW_ASSERT(bytes != nullptr);
    const bool valid = (length >= TRAILER_MIN_SIZE) && (GenCpControl::getU32(&bytes[0]) == TRAILER_MAGIC);
    if (valid) {
        trailer.blockId = GenCpControl::getU64(&bytes[8]);
        trailer.status = GenCpControl::getU16(&bytes[16]);
        trailer.validPayloadSize = GenCpControl::getU64(&bytes[20]);
    }
    return valid;
}

Transfers transfersFor(U32 payloadSize, U32 maxTransferSize, U32 alignment) {
    FW_ASSERT(alignment > 0);
    FW_ASSERT(maxTransferSize >= alignment, static_cast<FwAssertArgType>(maxTransferSize));
    Transfers transfers = {0, 0, 0, 0};
    transfers.transferSize = maxTransferSize - (maxTransferSize % alignment);
    FW_ASSERT(transfers.transferSize > 0);
    transfers.count = payloadSize / transfers.transferSize;
    const U32 rest = payloadSize % transfers.transferSize;
    transfers.final1 = rest - (rest % alignment);
    transfers.final2 = ((rest % alignment) != 0) ? alignment : 0;
    return transfers;
}

U32 alignUp(U32 size) {
    FW_ASSERT(size <= (0xFFFFFFFFu - TRANSFER_ALIGN), static_cast<FwAssertArgType>(size));
    return ((size + TRANSFER_ALIGN - 1) / TRANSFER_ALIGN) * TRANSFER_ALIGN;
}

}  // namespace StreamFraming
}  // namespace Blackfly
