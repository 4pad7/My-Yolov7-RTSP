project(ncnnyolov7)

cmake_minimum_required(VERSION 3.10)

set(OpenCV_DIR ${CMAKE_SOURCE_DIR}/opencv-mobile-4.5.1-android/sdk/native/jni)

find_package(OpenCV REQUIRED core imgproc)
set(ffmpeg_lib_dir ${CMAKE_SOURCE_DIR}/ffmpegAndroid-main/${ANDROID_ABI})
set(ffmpeg_head_dir ${CMAKE_SOURCE_DIR})
set(libcurl_lib_dir ${CMAKE_SOURCE_DIR}/libcurl/${ANDROID_ABI})
set(json_lib_dir ${CMAKE_SOURCE_DIR}/jsoncpp-master)
set(ncnn_DIR ${CMAKE_SOURCE_DIR}/ncnn-20231027-android-vulkan/${ANDROID_ABI}/lib/cmake/ncnn)
find_package(ncnn REQUIRED)
include_directories(${ffmpeg_lib_dir}/include)
include_directories(${CMAKE_SOURCE_DIR}/libcurl/include)
include_directories(${json_lib_dir}/include)
include_directories(${CMAKE_SOURCE_DIR}/stb-master)
add_library(ncnnyolov7 SHARED yoloncnn.cpp yolo.cpp ndkcamera.cpp)

#target_link_libraries(ncnnyolov7 ncnn ${OpenCV_LIBS} camera2ndk mediandk)

add_library(
        avformat
        SHARED
        IMPORTED
)

set_target_properties(
        avformat
        PROPERTIES IMPORTED_LOCATION
        ${ffmpeg_lib_dir}/libavformat.so
)

add_library(
        avcodec
        SHARED
        IMPORTED
)
set_target_properties(
        avcodec
        PROPERTIES IMPORTED_LOCATION
        ${ffmpeg_lib_dir}/libavcodec.so
)

add_library(avfilter
        SHARED
        IMPORTED
)
set_target_properties(avfilter
        PROPERTIES IMPORTED_LOCATION
        ${ffmpeg_lib_dir}/libavfilter.so
)

add_library(avdevice
        SHARED
        IMPORTED
)
set_target_properties(avdevice
        PROPERTIES IMPORTED_LOCATION
        ${ffmpeg_lib_dir}/libavdevice.so
)

add_library(avutil
        SHARED
        IMPORTED)
set_target_properties(avutil
        PROPERTIES IMPORTED_LOCATION
        ${ffmpeg_lib_dir}/libavutil.so
)

# Video format conversion library is mainly used for video conversion.
add_library(
        swscale
        SHARED
        IMPORTED
)
set_target_properties(
        swscale
        PROPERTIES IMPORTED_LOCATION
        ${ffmpeg_lib_dir}/libswscale.so
)
add_library(
        swresample
        SHARED
        IMPORTED
)
set_target_properties(
        swresample
        PROPERTIES IMPORTED_LOCATION
        ${ffmpeg_lib_dir}/libswresample.so
)

add_library(
        libcurl
        STATIC
        IMPORTED
)
set_target_properties(
        libcurl
        PROPERTIES IMPORTED_LOCATION
        ${libcurl_lib_dir}/libcurl.a)

add_library(
        lib_json
        SHARED
        ${json_lib_dir}/src/lib_json/json_reader.cpp
        ${json_lib_dir}/src/lib_json/json_tool.h
        ${json_lib_dir}/src/lib_json/json_value.cpp
        ${json_lib_dir}/src/lib_json/json_valueiterator.inl
        ${json_lib_dir}/src/lib_json/json_writer.cpp
        ${json_lib_dir}/include/json/allocator.h
        ${json_lib_dir}/include/json/assertions.h
        ${json_lib_dir}/include/json/config.h
        ${json_lib_dir}/include/json/forwards.h
        ${json_lib_dir}/include/json/json.h
        ${json_lib_dir}/include/json/json_features.h
        ${json_lib_dir}/include/json/reader.h
        ${json_lib_dir}/include/json/value.h
        ${json_lib_dir}/include/json/version.h
        ${json_lib_dir}/include/json/writer.h
)

#add_library(
#        stdm
#        SHARED
##        ${CMAKE_SOURCE_DIR}/stb-master/stb_image_write.h
#        C:/Users/user/Desktop/yolov7_rtsp_recoding_v1/app/src/main/jni/stb-master/stb_image_write.h
#)

target_link_libraries(ncnnyolov7
        ncnn
        ${OpenCV_LIBS}
        camera2ndk
        mediandk
        avformat
        avcodec
        avfilter
        avdevice
        avutil
        swresample
        swscale
        libcurl
        lib_json
        z
#        stdm
)
