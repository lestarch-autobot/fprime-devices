// ======================================================================
// \title  StreamFraming.hpp
// \brief  USB3 Vision stream leader, trailer and transfer sizes
// ======================================================================
#ifndef BLACKFLY_STREAMFRAMING_HPP
#define BLACKFLY_STREAMFRAMING_HPP

#include "Fw/FPrimeBasicTypes.hpp"

namespace Blackfly {
namespace StreamFraming {

static constexpr U32 LEADER_MAGIC = 0x4C563355u;   //!< "U3VL"
static constexpr U32 TRAILER_MAGIC = 0x54563355u;  //!< "U3VT"
static constexpr U32 LEADER_MIN_SIZE = 52;         //!< bytes of an image leader this component reads
static constexpr U32 TRAILER_MIN_SIZE = 28;        //!< bytes of a trailer this component reads
static constexpr U32 TRANSFER_ALIGN = 1024;        //!< leader and trailer buffers are multiples of this

//! Fields of an image leader
struct Leader {
    U64 blockId;
    U64 timestamp;  //!< camera timestamp, nanoseconds
    U32 pixelFormat;
    U32 width;
    U32 height;
    U32 offsetX;
    U32 offsetY;
};

//! Fields of a trailer
struct Trailer {
    U64 blockId;
    U64 validPayloadSize;
    U16 status;
};

//! Transfer sizes of one image payload
struct Transfers {
    U32 transferSize;  //!< bytes of each full transfer
    U32 count;         //!< number of full transfers
    U32 final1;        //!< bytes of the first final transfer
    U32 final2;        //!< bytes of the second final transfer
};

//! Parse a leader; false when the bytes are not an image leader
bool parseLeader(const U8* bytes, U32 length, Leader& leader);

//! Parse a trailer; false when the bytes are not a trailer
bool parseTrailer(const U8* bytes, U32 length, Trailer& trailer);

//! Transfer sizes for a payload, with full transfers of at most maxTransferSize and the camera's alignment
Transfers transfersFor(U32 payloadSize, U32 maxTransferSize, U32 alignment);

//! Size rounded up to a multiple of TRANSFER_ALIGN
U32 alignUp(U32 size);

}  // namespace StreamFraming
}  // namespace Blackfly

#endif
