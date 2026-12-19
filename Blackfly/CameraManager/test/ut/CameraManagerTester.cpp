// ======================================================================
// \title  CameraManagerTester.cpp
// \brief  Test harness of CameraManager: helpers
// ======================================================================
#include "CameraManagerTester.hpp"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "Fw/Dp/DpContainer.hpp"

namespace Blackfly {

namespace {
const U8 DESCRIPTION_SHA1[20] = {0xad, 0x43, 0x70, 0x39, 0x7b, 0xe7, 0xc6, 0x0b, 0x6c, 0x00,
                                 0xaf, 0x21, 0xb3, 0xba, 0xa2, 0x40, 0x54, 0xda, 0xeb, 0xf1};
}

// C++14: constants used by reference need a definition
constexpr FwSizeType CameraManagerTester::TEST_INSTANCE_QUEUE_DEPTH;
constexpr U8 CameraManagerTester::SLOT;
constexpr U32 CameraManagerTester::WIDTH;
constexpr U32 CameraManagerTester::HEIGHT;
constexpr U32 CameraManagerTester::PAYLOAD;
constexpr U32 CameraManagerTester::MAX_PAYLOAD;
constexpr U32 CameraManagerTester::TICK_MS;
constexpr U32 CameraManagerTester::SBRM;
constexpr U32 CameraManagerTester::SIRM;
constexpr U32 CameraManagerTester::MANIFEST;
constexpr U32 CameraManagerTester::SERIAL;
constexpr U32 CameraManagerTester::BAYER_RG8;
constexpr U32 CameraManagerTester::BAYER_RG12P;
constexpr U32 CameraManagerTester::IMAGE;
constexpr U32 CameraManagerTester::CHUNKS;
constexpr U32 CameraManagerTester::EXPOSURE_US;
constexpr I32 CameraManagerTester::GAIN_RAW;

CameraManagerTester::CameraManagerTester(bool configure)
    : CameraManagerGTestBase("CameraManagerTester", MAX_HISTORY_SIZE),
      component("CameraManager"),
      autoBuffer(true),
      refuseBuffer(false),
      shortBufferBy(0),
      buffersGiven(0),
      buffersReturned(0),
      pendingRequests(0),
      lastRequestSize(0),
      noticeBeforeProduct(0) {
    // The generated tester base leaves its bool parameter stand-ins unset and serializes them, valid or
    // not, at a parameter load: a defined value keeps the undefined behaviour sanitizer quiet
    this->paramSet_ISP_ENABLE(false, Fw::ParamValid::UNINIT);
    this->paramSet_REVERSE_X(false, Fw::ParamValid::UNINIT);
    this->paramSet_REVERSE_Y(false, Fw::ParamValid::UNINIT);
    this->paramSet_BLACK_LEVEL_CLAMPING_ENABLE(false, Fw::ParamValid::UNINIT);
    this->paramSet_GAMMA_ENABLE(false, Fw::ParamValid::UNINIT);
    this->paramSet_AAS_ROI_ENABLE(false, Fw::ParamValid::UNINIT);
    this->paramSet_COLOR_TRANSFORMATION_ENABLE(false, Fw::ParamValid::UNINIT);
    this->paramSet_SATURATION_ENABLE(false, Fw::ParamValid::UNINIT);
    this->paramSet_SHARPENING_ENABLE(false, Fw::ParamValid::UNINIT);
    this->paramSet_SHARPENING_AUTO(false, Fw::ParamValid::UNINIT);
    this->paramSet_DEFECT_CORRECT_STATIC_ENABLE(false, Fw::ParamValid::UNINIT);
    this->paramSet_FRAME_RATE_ENABLE(false, Fw::ParamValid::UNINIT);
    this->initComponents();
    this->connectPorts();
    char directory[] = "/tmp/cammgr-ut-XXXXXX";
    const char* const made = ::mkdtemp(directory);
    FW_ASSERT(made != nullptr);
    this->traceDirectory = made;
    this->seedCamera(this->camera);
    this->component.loadParameters();
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 1000, 500));
    if (configure) {
        this->configureScripted();
    }
}

CameraManagerTester::~CameraManagerTester() {
    this->component.stopReader();
    this->component.deinit();
    const std::string remove = "rm -rf " + this->traceDirectory;
    (void)::system(remove.c_str());
}

void CameraManagerTester::configureScripted(Backend::T backend, U32 maxPayload) {
    this->component.configureWithTransport(SLOT, backend, this->camera, this->traceDirectory.c_str(), TICK_MS,
                                           maxPayload);
}

// ----------------------------------------------------------------------
// Handlers
// ----------------------------------------------------------------------

void CameraManagerTester::productRequest_handler(FwDpIdType id, FwSizeType dataSize) {
    this->pushProductRequestEntry(id, dataSize);
    this->lastRequestSize = dataSize;
    this->pendingRequests++;
    if (this->autoBuffer) {
        this->pendingRequests--;
        if (this->refuseBuffer) {
            const Fw::Buffer none;
            this->sendProductResponse(id, none, Fw::Success::FAILURE);
        } else {
            if (this->bufferSource) {
                // Buffers of a real store (SimTests.cpp)
                const Fw::Buffer buffer = this->bufferSource(dataSize);
                this->buffersGiven++;
                this->sendProductResponse(id, buffer, buffer.isValid() ? Fw::Success::SUCCESS : Fw::Success::FAILURE);
                return;
            }
            // The size asked for is the size of the whole packet
            const FwSizeType size = dataSize - this->shortBufferBy;
            this->buffers.emplace_back(new std::vector<U8>(size, 0));
            const Fw::Buffer buffer(this->buffers.back()->data(), size, this->buffersGiven);
            this->buffersGiven++;
            this->sendProductResponse(id, buffer, Fw::Success::SUCCESS);
        }
    }
}

void CameraManagerTester::productSend_handler(FwDpIdType id, const Fw::Buffer& buffer) {
    // The notice of this image is already out
    if (this->fromPortHistory_imageStoredOut->size() == (this->productSendHistory->size() + 1)) {
        this->noticeBeforeProduct++;
    }
    if (this->productSink) {
        this->productsSunk++;
        this->productSink(buffer);
        return;
    }
    this->pushProductSendEntry(id, buffer);
}

void CameraManagerTester::giveBuffer() {
    this->sendBuffer();
    this->dispatchAll();
}

void CameraManagerTester::sendBuffer() {
    FW_ASSERT(this->pendingRequests > 0);
    this->pendingRequests--;
    this->buffers.emplace_back(new std::vector<U8>(this->lastRequestSize, 0));
    const Fw::Buffer buffer(this->buffers.back()->data(), this->lastRequestSize, this->buffersGiven);
    this->buffersGiven++;
    this->sendProductResponse(CameraManager::ContainerId::Image, buffer, Fw::Success::SUCCESS);
}

void CameraManagerTester::from_bufferReturnOut_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    this->buffersReturned++;
    if (this->bufferSink) {
        this->bufferSink(fwBuffer);
        return;
    }
    this->pushFromPortEntry_bufferReturnOut(fwBuffer);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

U32 CameraManagerTester::address(const char* feature) const {
    const RegisterTable::Feature* const found = RegisterTable::find(feature);
    FW_ASSERT(found != nullptr);
    return found->address;
}

U32 CameraManagerTester::flagsAddress(const char* feature) const {
    const RegisterTable::Feature* const found = RegisterTable::find(feature);
    FW_ASSERT(found != nullptr);
    return found->flagsAddress;
}

SlotState::T CameraManagerTester::state() const {
    return this->component.m_state;
}

void CameraManagerTester::seedCamera(ScriptedTransport& cam) {
    U8 address[8] = {0};
    cam.setRegister(0x0000, 0x00010000u);
    cam.setString(0x0044, "Blackfly S BFS-U3-244S8C", 64);
    cam.setString(0x0144, "12345678", 64);
    GenCpControl::putU32(address, MANIFEST);
    cam.setBytes(0x01D0, address, 8);
    GenCpControl::putU32(address, SBRM);
    cam.setBytes(0x01D8, address, 8);
    cam.setBytes(MANIFEST + 8 + 0x18, DESCRIPTION_SHA1, 20);
    cam.setRegister(SBRM + 0x00, 0x00010000u);
    cam.setRegister(SBRM + 0x14, 1024);
    cam.setRegister(SBRM + 0x18, 1024);
    GenCpControl::putU32(address, SIRM);
    cam.setBytes(SBRM + 0x20, address, 8);
    cam.setRegister(SIRM + 0x00, 0x0A000000u);  // payload alignment 1024
    cam.setRegister(SIRM + 0x10, 52);
    cam.setRegister(SIRM + 0x14, 32);
    for (U32 i = 0; i < RegisterTable::FEATURE_COUNT; i++) {
        const RegisterTable::Feature& feature = RegisterTable::FEATURES[i];
        if (feature.flagsAddress != RegisterTable::NO_ADDRESS) {
            cam.setRegister(feature.flagsAddress, 0xC0000000u);  // implemented, available, not locked
        }
        if (RegisterTable::needsAux(feature)) {
            cam.setRegister(feature.auxAddress,
                            (feature.conversion == RegisterTable::Conversion::FIXED_POINT) ? 8 : 1000000);
        }
    }
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        const RegisterTable::Feature& feature = RegisterTable::PARAMETERS[i];
        if (feature.flagsAddress != RegisterTable::NO_ADDRESS) {
            cam.setRegister(feature.flagsAddress, 0xC0000000u);
        }
        if (RegisterTable::needsAux(feature)) {
            cam.setRegister(feature.auxAddress,
                            (feature.conversion == RegisterTable::Conversion::FIXED_POINT) ? 8 : 1000000);
        }
    }
    // Every enumeration register holds its first entry
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        const RegisterTable::Feature& feature = RegisterTable::PARAMETERS[i];
        if (feature.type == RegisterTable::FeatureType::ENUMERATION) {
            cam.setRegister(feature.address, RegisterTable::ENTRIES[feature.entryOffset].value);
        }
    }
    cam.setRegister(this->address("Width"), WIDTH);
    cam.setRegister(this->address("Height"), HEIGHT);
    cam.setRegister(this->address("PayloadSize"), PAYLOAD);
    cam.setRegister(RegisterTable::EXPOSURE_TIME_MIN_ADDRESS, 16);
    cam.setRegister(RegisterTable::EXPOSURE_TIME_MAX_ADDRESS, 30000003);
    cam.setRegister(this->address("AcquisitionResultingFrameRate"), 500000);  // 1000000 / 500000 = 2 Hz
}

U32 CameraManagerTester::imageBytes(U32 width, U32 height, U32 format) {
    return ((width * height * ((format >> 16) & 0xFFu)) + 7) / 8;
}

void CameraManagerTester::setGeometry(U32 width, U32 height, U32 format, U32 chunkBytes) {
    this->camera.setRegister(this->address("Width"), width);
    this->camera.setRegister(this->address("Height"), height);
    this->camera.setRegister(this->address("PayloadSize"), imageBytes(width, height, format) + chunkBytes);
}

void CameraManagerTester::dispatchAll() {
    // A capture start sends itself a message per slice: bounded by the slices of the longest start
    U32 dispatched = 0;
    for (; (dispatched < 10000) && (this->component.m_queue.getMessagesAvailable() > 0); dispatched++) {
        (void)dispatchOne(this->component);
    }
    // The reader task may send a message at any time, so "empty" is not asserted: the bound is
    ASSERT_LT(dispatched, 10000u);
}

bool CameraManagerTester::pump(const std::function<bool()>& done, U32 limitMs) {
    bool finished = false;
    for (U32 waited = 0; (waited <= (limitMs * 5)) && (not finished); waited++) {
        this->dispatchAll();
        finished = done();
        if (not finished) {
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
    }
    return finished;
}

void CameraManagerTester::requestStart(U32 sequence) {
    this->invoke_to_captureIn(0, true, sequence);
    this->dispatchAll();
}

void CameraManagerTester::startCapture(U32 sequence) {
    this->requestStart(sequence);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
}

void CameraManagerTester::requestStop() {
    this->invoke_to_captureIn(0, false, 0);
    this->dispatchAll();
}

void CameraManagerTester::tick(U32 count) {
    for (U32 i = 0; i < count; i++) {
        this->invoke_to_schedIn(0, 0);
        this->dispatchAll();
    }
}

void CameraManagerTester::fillQueue() {
    for (U32 i = 0; (i < 100) && (this->component.m_queue.getMessagesAvailable() < TEST_INSTANCE_QUEUE_DEPTH); i++) {
        this->invoke_to_pingIn(0, 0xF000 + i);
    }
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), TEST_INSTANCE_QUEUE_DEPTH);
}

std::vector<U8> CameraManagerTester::imageOf(const FrameSpec& spec) const {
    std::vector<U8> image(this->component.m_storedInfo.imageBytes, 0);
    for (FwSizeType i = 0; i < image.size(); i++) {
        image[i] = static_cast<U8>(spec.fill + (i % 251));
    }
    return spec.image.empty() ? image : spec.image;
}

std::vector<U8> CameraManagerTester::chunksOf(U32 imageBytes, U32 exposureUs, I32 gainRaw) {
    std::vector<U8> chunks(CHUNKS, 0);
    GenCpControl::putU32(&chunks[0], 0x00000001u);
    GenCpControl::putU32(&chunks[4], imageBytes);
    GenCpControl::putU32(&chunks[8], exposureUs);
    GenCpControl::putU32(&chunks[12], 0x05040008u);
    GenCpControl::putU32(&chunks[16], 4);
    GenCpControl::putU32(&chunks[20], static_cast<U32>(gainRaw));
    GenCpControl::putU32(&chunks[24], 0x05200009u);
    GenCpControl::putU32(&chunks[28], 4);
    GenCpControl::putU32(&chunks[32], 0xDEADBEEFu);
    GenCpControl::putU32(&chunks[36], 0x07040002u);
    GenCpControl::putU32(&chunks[40], 4);
    return chunks;
}

std::vector<U8> CameraManagerTester::payloadOf(const FrameSpec& spec) const {
    std::vector<U8> payload = this->imageOf(spec);
    const std::vector<U8> chunks =
        spec.chunks.empty() ? chunksOf(this->component.m_storedInfo.imageBytes, spec.exposureUs, spec.gainRaw)
                            : spec.chunks;
    payload.insert(payload.end(), chunks.begin(), chunks.end());
    payload.resize(this->component.m_frame.payloadSize, 0);
    return payload;
}

std::vector<U8> CameraManagerTester::leaderOf(const FrameSpec& spec) {
    std::vector<U8> leader(52, 0);
    GenCpControl::putU32(&leader[0], StreamFraming::LEADER_MAGIC);
    GenCpControl::putU16(&leader[6], 52);
    GenCpControl::putU32(&leader[8], static_cast<U32>(spec.blockId & 0xFFFFFFFFu));
    GenCpControl::putU32(&leader[12], static_cast<U32>(spec.blockId >> 32));
    GenCpControl::putU16(&leader[18], 0x4001);
    GenCpControl::putU32(&leader[20], static_cast<U32>(spec.timestamp & 0xFFFFFFFFu));
    GenCpControl::putU32(&leader[24], static_cast<U32>(spec.timestamp >> 32));
    GenCpControl::putU32(&leader[28], spec.pixelFormat);
    GenCpControl::putU32(&leader[32], spec.width);
    GenCpControl::putU32(&leader[36], spec.height);
    GenCpControl::putU32(&leader[40], spec.offsetX);
    GenCpControl::putU32(&leader[44], spec.offsetY);
    return leader;
}

std::vector<U8> CameraManagerTester::trailerOf(const FrameSpec& spec) {
    std::vector<U8> trailer(32, 0);
    const U64 blockId = spec.trailerBlockIdSet ? spec.trailerBlockId : spec.blockId;
    GenCpControl::putU32(&trailer[0], StreamFraming::TRAILER_MAGIC);
    GenCpControl::putU16(&trailer[6], 32);
    GenCpControl::putU32(&trailer[8], static_cast<U32>(blockId & 0xFFFFFFFFu));
    GenCpControl::putU32(&trailer[12], static_cast<U32>(blockId >> 32));
    GenCpControl::putU16(&trailer[16], spec.trailerStatus);
    GenCpControl::putU32(&trailer[20], static_cast<U32>(spec.validPayload & 0xFFFFFFFFu));
    GenCpControl::putU32(&trailer[24], static_cast<U32>(spec.validPayload >> 32));
    return trailer;
}

std::vector<std::vector<U8>> CameraManagerTester::payloadItems(const FrameSpec& spec) const {
    std::vector<std::vector<U8>> items;
    std::vector<U8> payload = this->payloadOf(spec);
    FW_ASSERT(spec.payloadShortBy <= payload.size());
    payload.resize(payload.size() - spec.payloadShortBy);
    const StreamFraming::Transfers& transfers = this->component.m_frame.transfers;
    FwSizeType offset = 0;
    for (U32 i = 0; i < (transfers.count + 2); i++) {
        const U32 size = (i < transfers.count) ? transfers.transferSize
                                               : ((i == transfers.count) ? transfers.final1 : transfers.final2);
        if (size > 0) {
            const FwSizeType end = (offset + size < payload.size()) ? (offset + size) : payload.size();
            items.emplace_back(payload.begin() + offset, payload.begin() + end);
            offset = end;
        }
    }
    return items;
}

void CameraManagerTester::queuePayload(const FrameSpec& spec) {
    for (const std::vector<U8>& item : this->payloadItems(spec)) {
        this->camera.queueStream(item);
    }
}

void CameraManagerTester::queueFrame(const FrameSpec& spec) {
    std::vector<std::vector<U8>> items = this->payloadItems(spec);
    items.insert(items.begin(), leaderOf(spec));
    items.push_back(trailerOf(spec));
    this->camera.queueStreams(items);
}

void CameraManagerTester::storeFrame(const FrameSpec& spec) {
    const FwSizeType before = this->productSendHistory->size();
    // The reader takes a buffer only once it is armed
    ASSERT_TRUE(this->pump([this]() { return this->component.m_reader.armed; }));
    this->queueFrame(spec);
    ASSERT_TRUE(this->pump([this, before]() { return this->productSendHistory->size() > before; }));
}

void CameraManagerTester::discardFrame(const FrameSpec& spec) {
    const U32 before = this->component.m_discarded;
    ASSERT_TRUE(this->pump([this]() { return this->component.m_reader.armed; }));
    this->queueFrame(spec);
    ASSERT_TRUE(this->pump([this, before]() { return this->component.m_discarded > before; }));
}

void CameraManagerTester::waitDropReported() {
    for (U32 i = 0; (i < 5000) && (this->readerPendingDrops() == 0); i++) {
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    // The reader sends its report after it counts the drop, and before its next stream read: wait for that read to end
    const U32 waits = this->camera.emptyStreamWaits;
    for (U32 i = 0; (i < 5000) && (this->camera.emptyStreamWaits == waits); i++) {
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
}

bool CameraManagerTester::waitReaderParked() {
    return this->pump([this]() {
        this->component.m_readerLock.lock();
        const bool parked = (not this->component.m_reader.release);
        this->component.m_readerLock.unLock();
        return parked;
    });
}

U32 CameraManagerTester::readerPendingDrops() {
    this->component.m_readerLock.lock();
    const U32 pending = this->component.m_reader.pendingDrops;
    this->component.m_readerLock.unLock();
    return pending;
}

ImageInfo CameraManagerTester::infoOf(const Fw::Buffer& product) const {
    ImageInfo info;
    Fw::ExternalSerializeBuffer record(&product.getData()[Fw::DpContainer::DATA_OFFSET + sizeof(FwDpIdType)],
                                       ImageInfo::SERIALIZED_SIZE);
    record.setBuffLen(ImageInfo::SERIALIZED_SIZE);
    const Fw::SerializeStatus status = record.deserializeTo(info);
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK);
    return info;
}

const U8* CameraManagerTester::pixelsOf(const Fw::Buffer& product) const {
    return &product.getData()[Fw::DpContainer::DATA_OFFSET + CameraManager::SIZE_OF_Info_RECORD + sizeof(FwDpIdType) +
                              sizeof(FwSizeStoreType)];
}

void CameraManagerTester::expectFaulted() {
    ASSERT_EQ(this->state(), SlotState::FAULTED);
    ASSERT_GT(this->fromPortHistory_statusOut->size(), 0u);
    const FromPortEntry_statusOut& last =
        this->fromPortHistory_statusOut->at(this->fromPortHistory_statusOut->size() - 1);
    ASSERT_EQ(last.slot, SLOT);
    ASSERT_EQ(last.slotState, SlotState::FAULTED);
}

void CameraManagerTester::checkBuffers() {
    const U32 held = this->component.m_haveBuffer ? 1u : 0u;
    ASSERT_EQ(this->buffersGiven, this->productSendHistory->size() + this->buffersReturned + held);
}

std::string CameraManagerTester::truthDirectory() const {
    const std::string file = __FILE__;
    const std::string marker = "CameraManager/test/ut/";
    return file.substr(0, file.rfind(marker)) + "pathfinder/truth/";
}

// ----------------------------------------------------------------------
// First tests
// ----------------------------------------------------------------------

void CameraManagerTester::StartupIdle() {
    ASSERT_EQ(this->state(), SlotState::IDLE);
    ASSERT_EQ(this->camera.openCalls, 0u);
    ASSERT_EQ(this->camera.controlWrites, 0u);
    this->tick();
    ASSERT_TLM_State(0, SlotState::IDLE);
    ASSERT_EQ(this->camera.openCalls + this->camera.controlWrites + this->camera.controlReads, 0u);
    ASSERT_from_statusOut_SIZE(0);
}

void CameraManagerTester::StartCaptures() {
    this->requestStart(7);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    ASSERT_EVENTS_CaptureStarted_SIZE(1);
    ASSERT_EVENTS_CaptureStarted(0, 7, PAYLOAD, 2.0);
    ASSERT_from_statusOut(this->fromPortHistory_statusOut->size() - 1, SLOT, SlotState::CAPTURING);
    const std::vector<ScriptedTransport::Write> writes = this->camera.writes();
    ASSERT_GT(writes.size(), 10u);
    ASSERT_EQ(writes.back().address, this->address("AcquisitionStart"));
    ASSERT_EQ(writes.back().value, 1u);
    // Table order: reset, fixed, parameters, stream registers, start
    const I32 stop = this->camera.firstWriteIndex(this->address("AcquisitionStop"));
    const I32 mode = this->camera.firstWriteIndex(this->address("AcquisitionMode"));
    const I32 parameter = this->camera.firstWriteIndex(this->address("ExposureTime"));
    const I32 stream = this->camera.firstWriteIndex(SIRM + 0x18);
    ASSERT_EQ(stop, 0);
    ASSERT_LT(stop, mode);
    ASSERT_LT(mode, parameter);
    ASSERT_LT(parameter, stream);
    ASSERT_LT(stream, static_cast<I32>(writes.size()) - 1);
    ASSERT_EQ(this->camera.openCalls, 1u);
    this->storeFrame(FrameSpec());
    ASSERT_EQ(this->productSendHistory->size(), 1u);
}

}  // namespace Blackfly
