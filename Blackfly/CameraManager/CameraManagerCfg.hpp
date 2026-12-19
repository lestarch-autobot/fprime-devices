// ======================================================================
// \title  CameraManagerCfg.hpp
// \brief  Compile-time configuration of Blackfly::CameraManager
// ======================================================================
#ifndef BLACKFLY_CAMERAMANAGER_CFG_HPP
#define BLACKFLY_CAMERAMANAGER_CFG_HPP

#include "Fw/FPrimeBasicTypes.hpp"

namespace Blackfly {
namespace Cfg {

static constexpr U32 CONTROL_TRACE_CAPACITY = 1024;    //!< exchanges kept
static constexpr U32 PAYLOAD_TRANSFER_SIZE = 1048576;  //!< bytes per payload transfer
static constexpr U32 MAX_PENDING_ACKS = 32;            //!< per control exchange
static constexpr U32 MAX_IGNORED_ACKS = 8;             //!< per control exchange
static constexpr U32 BUFFER_WAIT_MS = 50;              //!< reader wait for an image buffer
static constexpr U32 STREAM_POLL_MS = 100;             //!< reader wait for a leader, payload part or trailer
static constexpr U32 START_BUDGET_MS = 10000;          //!< transport waits of one capture start
static constexpr U32 START_SLICE_MS = 250;             //!< transport waits of one start slice
static constexpr U32 ACK_WAIT_MAX_MS = 1000;           //!< longest wait for one acknowledgement
static constexpr U32 USB_QUEUED_TRANSFERS = 8;         //!< payload transfers queued at a time
static constexpr U32 CONTROL_WRITE_MAX_MS = 100;       //!< time limit of one control write, both transports
static constexpr U32 STREAM_RESET_MAX_MS = 100;        //!< time limit of the waits of one stream reset
static constexpr U32 STOP_MAX_MS = 1400;               //!< longest capture stop: write, acknowledgement, reset, park
static constexpr U32 READER_PARK_MS = 200;             //!< wait for the reader to park
static constexpr U32 OPEN_WAIT_MAX_MS = 1000;  //!< longest wait for an open or clear-halt made by the reader task
static constexpr U32 BUSY_MAX_MS = 1500;       //!< longest time the component thread services no input
static constexpr U32 QUEUE_RESERVE = 16;       //!< queue places kept beside the ticks of BUSY_MAX_MS

static constexpr U32 CONTROL_TRANSFER_MAX = 1024;  //!< largest command or acknowledgement, bytes
static constexpr U32 STREAM_STALL_WAITS = 50;      //!< empty stream waits that end a frame begun
static constexpr U32 SOCKET_LOCK_POLL_MS = 10;     //!< longest hold of the socket read lock
static constexpr U32 SOCKET_HELLO_WAIT_MS = 1000;  //!< wait for the HELLO record at open
static constexpr U32 DEVICE_NAME_SIZE = 108;       //!< USB serial string or socket path, with terminator
static constexpr U32 MAX_SLOT = 11;                //!< highest camera slot
static constexpr U32 AE_ACK_WAIT_MAX_MS = 100;     //!< longest wait for the acknowledgement of an exposure write
static constexpr U32 AE_WRITE_RETRY_IMAGES = 10;   //!< images without an exposure write after a failed one
static constexpr U32 POWER_RETRY_MS = 500;         //!< time between two tries to reach the camera with auto power
static constexpr U32 CHUNK_BYTES_MAX = 64;         //!< most chunk bytes after the image in one payload
static constexpr U32 CHUNK_DISCARD_REPORT_IMAGES = 100;  //!< chunk-data discards from one ChunkDataMissing to the next
static constexpr U32 CHUNK_COUNT_MAX = 8;          //!< most chunks read back from the end of one payload
static constexpr U32 POWER_ON_WAIT_MAX_S = 60;     //!< greatest POWER_ON_WAIT

}  // namespace Cfg
}  // namespace Blackfly

#endif
