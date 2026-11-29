cmake_minimum_required(VERSION 3.16)

if(NOT NYREXVJ_ABLETON_LINK_DIR OR NOT EXISTS "${NYREXVJ_ABLETON_LINK_DIR}/AbletonLinkConfig.cmake")
    message(FATAL_ERROR "NYREXVJ_ABLETON_LINK is on, but NYREXVJ_ABLETON_LINK_DIR does not point to a folder of the Ableton Link SDK (it must contain AbletonLinkConfig.cmake). Clone https://github.com/Ableton/link with --recurse-submodules and pass -DNYREXVJ_ABLETON_LINK_DIR=<folder>. Note that Link is GPL v2 or later, so a binary built this way is GPL.")
endif()
if(NOT EXISTS "${NYREXVJ_ABLETON_LINK_DIR}/modules/asio-standalone/asio/include/asio.hpp")
    message(FATAL_ERROR "The Ableton Link SDK in ${NYREXVJ_ABLETON_LINK_DIR} has no asio-standalone submodule. Run: git -C ${NYREXVJ_ABLETON_LINK_DIR} submodule update --init --recursive")
endif()

include("${NYREXVJ_ABLETON_LINK_DIR}/AbletonLinkConfig.cmake")

add_library(nvj_ableton_link INTERFACE)
target_link_libraries(nvj_ableton_link INTERFACE Ableton::Link)
