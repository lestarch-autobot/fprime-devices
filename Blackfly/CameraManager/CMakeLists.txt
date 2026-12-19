register_fprime_module(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CameraFeatureTypes.fpp"
        "${CMAKE_CURRENT_LIST_DIR}/CameraManagerTypes.fpp"
        "${CMAKE_CURRENT_LIST_DIR}/CameraManager.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/CameraManager.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/CameraManagerParams.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/GenCpControl.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/RegisterTable.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/RegisterTableData.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/SocketTransport.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/StreamFraming.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/UsbCallsLibusb.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/UsbTransport.cpp"
    DEPENDS
        Fw_Buffer
        Drv_Ports
        Fw_Dp
        Svc_Sched
        Svc_Ping
        Os
)
# libusb is a system library, not an F Prime module: a deployment requires every DEPENDS entry to be a target
if (TARGET ${FPRIME_CURRENT_MODULE})
    target_link_libraries(${FPRIME_CURRENT_MODULE} PUBLIC usb-1.0)
endif()

register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CameraFeatureTypes.fpp"
        "${CMAKE_CURRENT_LIST_DIR}/CameraManagerTypes.fpp"
        "${CMAKE_CURRENT_LIST_DIR}/CameraManager.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CameraManagerTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/CameraManagerTester.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ScriptedTransport.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ComponentTestsA.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ComponentTestsB.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ComponentTestsC.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ComponentTestsD.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/AeTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/PowerTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/LayerTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TransportTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/RandomTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/BenchTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/SimTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ParameterCases.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/ReviewTests.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/TickTests.cpp"
    DEPENDS
        Blackfly_CameraManager
        STest
        Svc_DpWriter
        Svc_DpCompressProc
        Svc_DpZLibCompressor
        Svc_BufferManager
        Svc_Subtopologies_DpCompression_DpCompressionConfig
    UT_AUTO_HELPERS
)
if (TARGET Blackfly_CameraManager_ut_exe)
    # The simulator program the component tests CM-4 to CM-10 start, and the ground check they run
    target_compile_definitions(Blackfly_CameraManager_ut_exe PRIVATE
        CAMMGR_CAMSIM_BINARY="$<TARGET_FILE:blackfly-camsim>"
        CAMMGR_GROUND_CHECK="${CMAKE_CURRENT_LIST_DIR}/test/component/ground_check.py")
    add_dependencies(Blackfly_CameraManager_ut_exe blackfly-camsim)
endif()
