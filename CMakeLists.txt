cmake_minimum_required(VERSION 3.19)
project(TankTrouble)

set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()
set(TANK_TROUBLE_SRC Tank.cc
        Shell.cc
        Block.cc
        Object.cc
        util/Vec.cc
        util/Math.cc
        util/Id.cc
        Maze.cc
        Controller.cc
        controller/LocalController.cc
        controller/OnlineController.cc
        protocol/Codec.cc
        event/ControlEvent.cc
        smithAI/AgentSmith.cc
        smithAI/DodgeStrategy.cc
        smithAI/AStar.cc
        smithAI/ContactStrategy.cc
        smithAI/AttackStrategy.cc
        view/EntryView.cc
        view/LoginView.cc
        view/GameLobby.cc
        view/GameView.cc
        view/component/GameArea.cc
        view/component/KnockoutEffects.cc
        view/component/RoomItem.cc
        view/component/PlayerInfoItem.cc
        Window.cc)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-3.0)
include(cmake/Ev.cmake)
add_patched_ev()

# The pinned ev revision relies on indirect includes for std::find and uint16_t.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(reactor PRIVATE -includealgorithm -includecstdint)
    target_compile_options(net PRIVATE -includealgorithm -includecstdint)
endif()

add_library(tanktrouble_game STATIC ${TANK_TROUBLE_SRC})
target_include_directories(tanktrouble_game PUBLIC .)
target_link_libraries(tanktrouble_game PUBLIC PkgConfig::GTKMM net reactor Threads::Threads)

add_executable(TankTrouble main.cc)
target_link_libraries(TankTrouble PRIVATE tanktrouble_game)

include(CTest)
if(BUILD_TESTING)
    add_executable(practice_course_test tests/practice_course.cc)
    target_link_libraries(practice_course_test PRIVATE tanktrouble_game)
    add_test(NAME practice_course COMMAND practice_course_test)
    add_executable(wall_steering_test tests/wall_steering.cc)
    target_link_libraries(wall_steering_test PRIVATE tanktrouble_game)
    add_test(NAME wall_steering COMMAND wall_steering_test)
    add_executable(local_duel_test tests/local_duel.cc)
    target_link_libraries(local_duel_test PRIVATE tanktrouble_game)
    add_test(NAME local_duel COMMAND local_duel_test)
    add_executable(knockout_effects_test tests/knockout_effects.cc)
    target_link_libraries(knockout_effects_test PRIVATE tanktrouble_game)
    add_test(NAME knockout_effects COMMAND knockout_effects_test)
    add_executable(connection_cleanup_test tests/connection_cleanup.cc)
    target_link_libraries(connection_cleanup_test PRIVATE tanktrouble_game)
    add_test(NAME connection_cleanup COMMAND connection_cleanup_test)
endif()

include(GNUInstallDirs)
install(TARGETS TankTrouble RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/io.github.xiaopeng_he.TankTrouble.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/tanktrouble RENAME copyright)

set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME "tanktrouble")
set(CPACK_PACKAGE_VERSION "0.1.0")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "GTK tank maze battles and target practice")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/xiaopeng-he/TankTrouble")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_VERSION "${CPACK_PACKAGE_VERSION}")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "TankTrouble contributors")
set(CPACK_DEBIAN_PACKAGE_SECTION games)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libgtkmm-3.0-1t64, libc6 (>= 2.41), libstdc++6 (>= 14)")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "fonts-noto-cjk")
set(CPACK_STRIP_FILES ON)
set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/NormalizeDirectories.cmake")
include(CPack)
