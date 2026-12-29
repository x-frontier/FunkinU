cmake_minimum_required(VERSION 3.16)
project(FunkinWiiU C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(funkin src/main.cpp)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
pkg_check_modules(SDL2_MIXER REQUIRED SDL2_mixer)
pkg_check_modules(SDL2_IMAGE REQUIRED SDL2_image)
pkg_check_modules(SDL2_TTF REQUIRED SDL2_ttf)
target_include_directories(funkin PRIVATE ${SDL2_INCLUDE_DIRS} ${SDL2_MIXER_INCLUDE_DIRS} ${SDL2_IMAGE_INCLUDE_DIRS} ${SDL2_TTF_INCLUDE_DIRS})
target_link_directories(funkin PRIVATE ${SDL2_LIBRARY_DIRS} ${SDL2_MIXER_LIBRARY_DIRS} ${SDL2_IMAGE_LIBRARY_DIRS} ${SDL2_TTF_LIBRARY_DIRS})
target_link_libraries(funkin PRIVATE ${SDL2_LIBRARIES} ${SDL2_MIXER_LIBRARIES} ${SDL2_IMAGE_LIBRARIES} ${SDL2_TTF_LIBRARIES} wut)
if(COMMAND wut_create_rpx)
    wut_create_rpx(funkin)
endif()
if(COMMAND wut_create_wuhb)
    wut_create_wuhb(funkin
        NAME "Friday Night Funkin"
        SHORTNAME "FunkinU"
        AUTHOR "Aurou"
        ICON meta/icon.png
        TVSPLASH meta/splash-tv.png
        DRCSPLASH meta/splash-drc.png
        CONTENT content
    )
endif()
