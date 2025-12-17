#include <android/asset_manager_jni.h>
#include <android/native_window_jni.h>
#include <android/native_window.h>

#include <android/log.h>

#include <jni.h>
#include <thread>
#include <string>
#include <vector>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <platform.h>
#include <benchmark.h>

#include "yolo.h"

#include "ndkcamera.h"

#include <opencv2/core/core.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include <opencv2/opencv.hpp>
#include <json/json.h>
//#include <media/NdkMediaCodec.h>
//#include <media/NdkMediaExtractor.h>
//#include <media/NdkMediaFormat.h>

#if __ARM_NEON
#include <arm_neon.h>
#endif // __ARM_NEON

static int draw_unsupported(cv::Mat& rgb)
{
    const char text[] = "unsupported";

    int baseLine = 0;
    cv::Size label_size = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, 1.0, 1, &baseLine);

    int y = (rgb.rows - label_size.height) / 2;
    int x = (rgb.cols - label_size.width) / 2;

    cv::rectangle(rgb, cv::Rect(cv::Point(x, y), cv::Size(label_size.width, label_size.height + baseLine)),
                  cv::Scalar(255, 255, 255), -1);

    cv::putText(rgb, text, cv::Point(x, y + label_size.height),
                cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 0, 0));

    return 0;
}

static int draw_fps(cv::Mat& rgb)
{
    // resolve moving average
    float avg_fps = 0.f;
    {
        static double t0 = 0.f;
        static float fps_history[10] = {0.f};
        double t1 = ncnn::get_current_time();
        if (t0 == 0.f)
        {
            t0 = t1;
            return 0;
        }
        float fps = 1000.f / (t1 - t0);
        t0 = t1;

        for (int i = 9; i >= 1; i--)
        {
            fps_history[i] = fps_history[i - 1];
        }
        fps_history[0] = fps;

        if (fps_history[9] == 0.f)
        {
            return 0;
        }

        for (int i = 0; i < 10; i++)
        {
            avg_fps += fps_history[i];
        }
        avg_fps /= 10.f;
    }
    char text[32];
    sprintf(text, "FPS=%.2f", avg_fps);
    int baseLine = 0;
    cv::Size label_size = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &baseLine);
    int y = 0;
    int x = rgb.cols - label_size.width;
    cv::rectangle(rgb, cv::Rect(cv::Point(x, y), cv::Size(label_size.width, label_size.height + baseLine)),
                  cv::Scalar(255, 255, 255), -1);
    cv::putText(rgb, text, cv::Point(x, y + label_size.height),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0));

    return 0;
}

static Yolo* g_yolo = 0;
static ncnn::Mutex lock;


class MyNdkCamera : public NdkCameraWindow
{
public:
    virtual void on_image_render(cv::Mat& rgb) const;
};

void MyNdkCamera::on_image_render(cv::Mat& rgb) const
{
    // nanodet
    {
        ncnn::MutexLockGuard g(lock);

        if (g_yolo)
        {
            std::vector<Object> objects;
            g_yolo->detect(rgb, objects);

            g_yolo->draw(rgb, objects);
        }
        else
        {
            draw_unsupported(rgb);
        }
    }

    draw_fps(rgb);
}

static MyNdkCamera* g_camera = 0;

extern "C" {
#include <libavformat/avformat.h>      // avformat_open_input, avformat_find_stream_info, AVFormatContext
#include <libavcodec/avcodec.h>        // avcodec_find_decoder, AVCodec, AVCodecContext
#include <libswscale/swscale.h>        // sws_getContext, sws_scale
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>        // av_image_get_buffer_size, av_image_fill_arrays
#include <libavutil/opt.h>             // optional, for setting codec context options
#include <libavutil/pixfmt.h>          // AVPixelFormat
#include <curl/curl.h>

JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *reserved) {
    __android_log_print(ANDROID_LOG_DEBUG, "ncnn", "JNI_OnLoad");

    g_camera = new MyNdkCamera;

    return JNI_VERSION_1_4;
}

JNIEXPORT void JNI_OnUnload(JavaVM *vm, void *reserved) {
    __android_log_print(ANDROID_LOG_DEBUG, "ncnn", "JNI_OnUnload");

    {
        ncnn::MutexLockGuard g(lock);

        delete g_yolo;
        g_yolo = 0;
    }

    delete g_camera;
    g_camera = 0;
}

// public native boolean loadModel(AssetManager mgr, int modelid, int cpugpu);
JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_loadModel(JNIEnv *env, jobject thiz, jobject assetManager,
                                                 jint modelid, jint cpugpu) {
    if (modelid < 0 || modelid > 6 || cpugpu < 0 || cpugpu > 1) {
        return JNI_FALSE;
    }

    AAssetManager *mgr = AAssetManager_fromJava(env, assetManager);

    __android_log_print(ANDROID_LOG_DEBUG, "ncnn", "loadModel %p", mgr);

    const char *modeltypes[] =
            {
                    "best_YOLOv7-tiny_WOTR_6+stair+v8_DSH+Gen+Aug",
                    "best_YOLOv7-tiny_WOTR_6+stair+v8_DSH+Gen+Aug",
                    "best_sim"

            };

    const int target_sizes[] =
            {
                    640,
            };

    const float norm_vals[][3] =
            {
                    {1 / 255.f, 1 / 255.f, 1 / 255.f},
            };

    const char *modeltype = modeltypes[(int) modelid];
    int target_size = target_sizes[(int) modelid];
    bool use_gpu = (int) cpugpu == 1;
    __android_log_print(ANDROID_LOG_INFO, "modelid", "modelid:%d", modelid);
    // reload
    {
        ncnn::MutexLockGuard g(lock);

        if (use_gpu && ncnn::get_gpu_count() == 0) {
            // no gpu
            delete g_yolo;
            g_yolo = 0;
        } else {
            if (!g_yolo)
                g_yolo = new Yolo;
            g_yolo->load(mgr, modeltype, target_size, norm_vals[(int) modelid], use_gpu);
        }
    }

    return JNI_TRUE;
}

// public native boolean openCamera(int facing);
JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_openCamera(JNIEnv *env, jobject thiz, jint facing) {
    if (facing < 0 || facing > 1)
        return JNI_FALSE;

    __android_log_print(ANDROID_LOG_DEBUG, "ncnn", "openCamera %d", facing);

    g_camera->open((int) facing);

    return JNI_TRUE;
}

// public native boolean closeCamera();
JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_closeCamera(JNIEnv *env, jobject thiz) {
    __android_log_print(ANDROID_LOG_DEBUG, "ncnn", "closeCamera");

    g_camera->close();

    return JNI_TRUE;
}

// public native boolean setOutputWindow(Surface surface);
JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_setOutputWindow(JNIEnv *env, jobject thiz, jobject surface) {
    ANativeWindow *win = ANativeWindow_fromSurface(env, surface);

    __android_log_print(ANDROID_LOG_DEBUG, "ncnn", "setOutputWindow %p", win);

    g_camera->set_window(win);

    return JNI_TRUE;
}


static ANativeWindow *nativeWindow = nullptr;
volatile bool stop_requested = false;

//======================================================
//AVFormatContext *fmt_ctx = avformat_alloc_context();
AVFormatContext *fmt_ctx = nullptr;
AVPacket *packet = av_packet_alloc();
AVFrame *frame = av_frame_alloc();
AVFrame *frameRGB = av_frame_alloc();
const char *rtsp_url = nullptr;
AVCodecContext *codec_ctx;
int video_stream_index;
//int audio_stream_index;
struct SwsContext *sws_ctx;
//AVCodecContext* audio_ctx = nullptr;
SwrContext* swr_ctx = nullptr;
int codec_width = 0;
int codec_height = 0;
AVDictionary *opts = nullptr;
AVDictionary *codec_opts = nullptr;
uint8_t *rgb_buffer = nullptr;
int frame_skip_interval = 5;  // 每 3 幀只解碼 1 幀
int packet_count = 0;
const char *temppath = nullptr;
//static char response_buffer[65536];
//static size_t response_offset = 0;
char errs[512] = {0};
bool saveImage= false;
bool finish_saveimg  = false;
const char* audio_b64_copy;
int sr_copy;
ANativeWindow_Buffer windowBuffer;
cv::Mat final_rgba;


//======================================================
static float vote[6] = {0, 0, 0, 0, 0, 0};
static float vote_weight[6] = {0.2, 0.2, 0.5, 0.5, 1.5, 2};
static float position[6][3] = {0, 0, 0,
                               0, 0, 0,
                               0, 0, 0,
                               0, 0, 0,
                               0, 0, 0,
                               0, 0, 0};
static float vote_result[6] = {0};
static int voting_count=0;
static bool canget_vote=false;
static int return_maxindex;
size_t max_index=0;
static int return_pos_max_index;
size_t pos_max_index=0;
float x;
float y;
float w;
float h;
float center_x;
float center_y;
int img_w;
int img_h;
//======================================================

JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_init_1RTSP(JNIEnv *env, jobject thiz, jstring rtsp_url_) {
//    const char* rtsp_url = env->GetStringUTFChars(rtsp_url_, nullptr);
    rtsp_url = env->GetStringUTFChars(rtsp_url_, nullptr);


    if (fmt_ctx) {
        avformat_close_input(&fmt_ctx);
    }

    // ✅ 重新分配 fmt_ctx
    fmt_ctx = avformat_alloc_context();

    if (!fmt_ctx) {
        env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
        __android_log_print(ANDROID_LOG_ERROR, "RTSP", "Failed to allocate format context");
        return JNI_FALSE;
    }

    avformat_network_init();

//    AVDictionary* opts = nullptr;
    av_dict_set(&opts, "rtsp_transport", "tcp", 0);
    av_dict_set(&opts, "skip_initial_bytes", "1", 0);
//    av_dict_set(&opts, "fflags", "nobuffer+discardcorrupt+genpts", 0);
//    av_dict_set(&opts, "flags", "low_delay", 0);

    if (avformat_open_input(&fmt_ctx, rtsp_url, nullptr, &opts) < 0) { //開啟多媒體來源丟入fmt_ctx
        avformat_free_context(fmt_ctx);
        env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
        __android_log_print(ANDROID_LOG_INFO, "avformat_open_input", "!avformat_open_input");
        return JNI_FALSE;
    }

    if (avformat_find_stream_info(fmt_ctx, nullptr) < 0) { //取得串流詳細資訊
        avformat_close_input(&fmt_ctx);
        env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
        __android_log_print(ANDROID_LOG_INFO, "avformat_find_stream_info",
                            "!avformat_find_stream_info");
        return JNI_FALSE;
    }

    video_stream_index = -1;
//    audio_stream_index = -1;
    for (unsigned int i = 0; i < fmt_ctx->nb_streams; ++i) {
        if (fmt_ctx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) { //找第一個視訊串流
            video_stream_index = i;
            break;
        }
//        else if (fmt_ctx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO)
//            audio_stream_index = i;
    }

//    if (video_stream_index == -1 && audio_stream_index == -1 ) {
//        avformat_close_input(&fmt_ctx);
//        env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
//        __android_log_print(ANDROID_LOG_INFO, "video_stream_index", "!video_stream_index");
//        return JNI_FALSE;
//    }

    AVCodecParameters *codecpar = fmt_ctx->streams[video_stream_index]->codecpar;//取得找到的視訊串流的 解碼參數，例如解析度、編碼格式（如 H264）、像素格式等
    const AVCodec *codec = avcodec_find_decoder(codecpar->codec_id); //取得可用解碼器 (只是名字而已)
//    const AVCodec* codec = avcodec_find_decoder_by_name("MJPEG");

//    __android_log_print(ANDROID_LOG_INFO, "codec", "codec ID:1111");
    __android_log_print(ANDROID_LOG_INFO, "codec", "codec ID: %d", codecpar->codec_id);

    if (!codec) {
        avformat_close_input(&fmt_ctx);
        __android_log_print(ANDROID_LOG_INFO, "codec", "NOT FOUND CODEC");
        env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
        return JNI_FALSE;
    }
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "1");
    codec_ctx = avcodec_alloc_context3(codec); //分配解碼器實際記憶體位置

    if (!codec_ctx) {
        avformat_close_input(&fmt_ctx);
        env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
        return JNI_FALSE;
    }


//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "2");

    if (avcodec_parameters_to_context(codec_ctx, codecpar) < 0) { //將解碼參數複製到fmt_ctx上下文
        avcodec_free_context(&codec_ctx);
        avformat_close_input(&fmt_ctx);
        env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
        return JNI_FALSE;
    }
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "%dx%d",codec_ctx->width,codec_ctx->height);
    codec_width = codec_ctx->width;
    codec_height = codec_ctx->height;
//    return JNI_FALSE;
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "3");

//    AVDictionary* codec_opts = nullptr;
    av_dict_set(&codec_opts, "threads", "8", 0); //解碼器opt

    if (avcodec_open2(codec_ctx, codec, &codec_opts) < 0) { //開啟指定解碼器
        avcodec_free_context(&codec_ctx);
        avformat_close_input(&fmt_ctx);
        env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
        return JNI_FALSE;
    }
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "3");


//    if (audio_stream_index != -1) {
//        AVCodecParameters* audio_codecpar = fmt_ctx->streams[audio_stream_index]->codecpar;
//        const AVCodec* audio_codec = avcodec_find_decoder(audio_codecpar->codec_id);
//        audio_ctx = avcodec_alloc_context3(audio_codec);
//        avcodec_parameters_to_context(audio_ctx, audio_codecpar);
//        avcodec_open2(audio_ctx, audio_codec, nullptr);
//
//        // 初始化 audio resampler（轉成 PCM）
//        swr_ctx = swr_alloc_set_opts(nullptr,
//                                     AV_CH_LAYOUT_STEREO, AV_SAMPLE_FMT_S16, audio_ctx->sample_rate,
//                                     audio_ctx->channel_layout, audio_ctx->sample_fmt, audio_ctx->sample_rate,
//                                     0, nullptr);
//        swr_init(swr_ctx);
//    }

    env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);

    return JNI_TRUE;
}

JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_init_1buffer(JNIEnv *env, jobject thiz, jobject surface) {
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "4");
    if (nativeWindow != nullptr) {
        ANativeWindow_release(nativeWindow);
        nativeWindow = nullptr;
    }
    nativeWindow = ANativeWindow_fromSurface(env, surface);

    if (!nativeWindow) {
        __android_log_print(ANDROID_LOG_ERROR, "Surface",
                            "ANativeWindow_fromSurface returned null");
        return JNI_FALSE;
    }
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "5");

//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "%dx%d",codec_width,codec_height);
    //ANativeWindow_setBuffersGeometry(nativeWindow, codec_width, codec_height,WINDOW_FORMAT_RGBA_8888);
    ANativeWindow_setBuffersGeometry(nativeWindow, codec_height, codec_width,
                                     WINDOW_FORMAT_RGBA_8888);
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "5");
    if (!packet || !frame || !frameRGB) {
        __android_log_print(ANDROID_LOG_ERROR, "ALLOC", "Failed to allocate packet or frames");
        packet = av_packet_alloc();
        frame = av_frame_alloc();
        frameRGB = av_frame_alloc();
//        if (packet) av_packet_free(&packet);
//        if (frame) av_frame_free(&frame);
//        if (frameRGB) av_frame_free(&frameRGB);
//        return JNI_FALSE;
    }
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "6");
//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "%dx%d", codec_width, codec_height);


    int rgb_buffer_size = av_image_get_buffer_size(AV_PIX_FMT_RGB24, codec_width, codec_height, 32);
    rgb_buffer = (uint8_t *) av_malloc(rgb_buffer_size * sizeof(uint8_t));

    if (!rgb_buffer) {
        __android_log_print(ANDROID_LOG_ERROR, "ALLOC", "Failed to allocate rgb_buffer");
        return JNI_FALSE;
    }

//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "6");
    av_image_fill_arrays(frameRGB->data, frameRGB->linesize, rgb_buffer,
                         AV_PIX_FMT_RGB24, codec_width, codec_height, 32);
    if (!frameRGB->data[0]) {
        __android_log_print(ANDROID_LOG_ERROR, "ALLOC", "frameRGB->data[0] is null after fill");
        return JNI_FALSE;
    }
    __android_log_print(ANDROID_LOG_INFO, "pix_fmt ", "pix_fmt :%d", codec_ctx->pix_fmt);

    sws_ctx = sws_getContext(codec_width, codec_height, codec_ctx->pix_fmt,
                             codec_width, codec_height, AV_PIX_FMT_RGB24,
                             SWS_BILINEAR, nullptr, nullptr, nullptr);

//    __android_log_print(ANDROID_LOG_INFO, "null pointer", "7");
    return JNI_TRUE;
}

bool saveMatToPNG(const cv::Mat& mat, const std::string& path) {
    cv::Mat rgba;
    if (mat.channels() == 3) {
        cv::cvtColor(mat, rgba, cv::COLOR_BGR2RGBA);
    } else if (mat.channels() == 1) {
        cv::cvtColor(mat, rgba, cv::COLOR_GRAY2RGBA);
    } else if (mat.channels() == 4) {
        rgba = mat;
    } else {
        __android_log_print(ANDROID_LOG_ERROR, "saveMatToPNG", "Unsupported channel count: %d", mat.channels());
        return false;
    }

    size_t stride_in_bytes = rgba.step;
    int width = rgba.cols;
    int height = rgba.rows;

    __android_log_print(ANDROID_LOG_INFO, "saveMatToPNG", "Saving PNG: %s (width=%d height=%d stride=%d channels=4)", path.c_str(), width, height, stride_in_bytes);

    int success = stbi_write_png(path.c_str(), width, height, 4, rgba.data,  static_cast<int>(stride_in_bytes));

    if (!success) {
        __android_log_print(ANDROID_LOG_ERROR, "saveMatToPNG", "Failed to save PNG: %s", path.c_str());
    } else {
        __android_log_print(ANDROID_LOG_INFO, "saveMatToPNG", "Successfully saved PNG: %s", path.c_str());
    }
    return success != 0;
}
JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_start_1RTSP(JNIEnv *env, jobject thiz, jobject surface) {


//    int frame_skip_interval = 3;  // 每 3 幀只解碼 1 幀
//    int packet_count = 0;

    if (av_read_frame(fmt_ctx, packet) >= 0) {
//        __android_log_print(ANDROID_LOG_INFO, "null pointer", "7");
        if (!stop_requested && packet->stream_index == video_stream_index) {

//            if (packet_count++ % 3 != 0) {
//                av_packet_unref(packet);
//                continue;  // 丟掉這幀，不送進解碼器
//            }
//            __android_log_print(ANDROID_LOG_INFO, "null pointer", "8");
            if (avcodec_send_packet(codec_ctx, packet) == 0) {

                if (avcodec_receive_frame(codec_ctx, frame) == 0) {

                    if (packet_count++ % frame_skip_interval != 0 or stop_requested) {
                        __android_log_print(ANDROID_LOG_INFO, "null pointer", "inin");

                    } else {
                        sws_scale(sws_ctx, frame->data, frame->linesize, 0, codec_height,
                                  frameRGB->data, frameRGB->linesize);

                        cv::Mat RGB_mat(codec_height, codec_width, CV_8UC3, frameRGB->data[0],
                                        frameRGB->linesize[0]);

                        //向左轉90度
                        cv::Mat rotated_mat;
                        // 使用 ROTATE_90_CLOCKWISE (順時針)
                        cv::rotate(RGB_mat, rotated_mat, cv::ROTATE_90_COUNTERCLOCKWISE);

                        // 將轉好的圖 (直向) 覆蓋回 RGB_mat
                        // 現在 RGB_mat 的寬度變窄，高度變高了
                        RGB_mat = rotated_mat;

                        ncnn::MutexLockGuard g(lock);
//                        __android_log_print(ANDROID_LOG_INFO, "null pointer", "9");
                        if (RGB_mat.empty()) {
                            __android_log_print(ANDROID_LOG_INFO, "null pointer", "empty image");
                        }
                        if (g_yolo) {
                            std::vector<Object> objects;
//                            __android_log_print(ANDROID_LOG_INFO, "null pointer", "9.1");
                            g_yolo->detect(RGB_mat, objects);
                            voting_count=voting_count+1;
                            for (size_t i = 0; i < objects.size(); i++)
                            {
                                const Object &obj = objects[i];

                                x=obj.rect.x;
                                y=obj.rect.y;
                                w = obj.rect.width;
                                h = obj.rect.height;
                                center_x = x + w / 2.0f;
                                center_y = y + h / 2.0f;
                                img_w=RGB_mat.cols;
                                img_h=RGB_mat.rows;
                                if (center_y> (float(img_h)/2))
                                {
                                    vote[obj.label]=vote[obj.label]+ 1;
                                    //position
                                    if (center_x>0 && center_x<=(float(img_w)/3))
                                    {
                                        position[obj.label][0]=position[obj.label][0]+1;
                                    }
                                    else if (center_x>(float(img_w)/3) && center_x<=(2*float(img_w)/3))
                                    {
                                        position[obj.label][1]=position[obj.label][1]+1;
                                    }
                                    else if (center_x>(2*float(img_w)/3) && center_x<=float(img_w))
                                    {
                                        position[obj.label][2]=position[obj.label][2]+1;
                                    }

                                }
                            }
                            if (voting_count>=25)
                            {


                                float max = vote_result[0];
                                max_index=0;
                                float pos_max=0;
                                pos_max_index=-1;

                                for(size_t i = 0; i < sizeof(vote) / sizeof(vote[0]); i++)
                                {
                                    vote_result[i]=vote[i]*vote_weight[i];
                                    if (vote_result[i] > max) {
                                        max=vote_result[i];
                                        max_index=i;
                                    }
                                }
                                for(size_t j = 0; j < sizeof(position[0]) / sizeof(position[0][0]); j++)
                                {

                                    if (position[max_index][j] > pos_max) {
                                        pos_max=position[max_index][j];
                                        pos_max_index=j;
                                    }
                                }

                                __android_log_print(ANDROID_LOG_DEBUG, "max_index", "max_index: %zu",max_index);

                                if (vote_result[max_index]>=12.5)
                                {
                                    return_maxindex = static_cast<int>(max_index);
                                } else
                                {
                                    return_maxindex=-1;
                                }

                                return_pos_max_index=static_cast<int>(pos_max_index);

                                canget_vote=true;
                                voting_count=0;

                                for (int i = 0; i < sizeof(vote_result) / sizeof(vote_result[0]); i++) {
                                    __android_log_print(ANDROID_LOG_DEBUG, "max_index", "vote_result:%d %f",i,vote_result[i]);
                                    vote_result[i] = 0;
                                    vote[i]=0;
                                }
                                memset(position, 0, sizeof(position));

                            }
//                            __android_log_print(ANDROID_LOG_INFO, "null pointer", "9.11");
                            g_yolo->draw(RGB_mat, objects);
//                            __android_log_print(ANDROID_LOG_INFO, "null pointer", "9.2");
                        } else {
                            draw_unsupported(RGB_mat);
//                            __android_log_print(ANDROID_LOG_INFO, "null pointer", "9.3");
                        }
                        draw_fps(RGB_mat);
//                        __android_log_print(ANDROID_LOG_INFO, "null pointer", "9.5");


                        cv::cvtColor(RGB_mat, final_rgba, cv::COLOR_RGB2RGBA);
                        if (saveImage)
                        {
                            finish_saveimg = saveMatToPNG(final_rgba, temppath);
                            saveImage = false;
                            finish_saveimg = true;
                        }


//                        __android_log_print(ANDROID_LOG_INFO, "null pointer", "10");
                        if (ANativeWindow_lock(nativeWindow, &windowBuffer, nullptr) == 0) {
                            uint8_t *dst = (uint8_t *) windowBuffer.bits;
                            //int copy_width_bytes = codec_width * 4;  // 每行 RGBA 佔 4 bytes
                            int copy_width_bytes = final_rgba.cols * 4;
                            int dstStrideBytes = windowBuffer.stride * 4;

                            //for (int h = 0; h < codec_height; ++h) {
                            for (int h = 0; h < final_rgba.rows; ++h) {
                                memcpy(dst + h * dstStrideBytes, final_rgba.ptr<uint8_t>(h),
                                       copy_width_bytes);
                            }

                            ANativeWindow_unlockAndPost(nativeWindow);
//                            __android_log_print(ANDROID_LOG_INFO, "null pointer", "11");
                        }
                    }
                }
            }
//            else if (packet->stream_index == audio_stream_index) {
//                avcodec_send_packet(audio_ctx, packet);
//                if (avcodec_receive_frame(audio_ctx, frame) == 0){
//
//                    uint8_t* out_buffer;
//                    int out_linesize;
//                    av_samples_alloc(&out_buffer, &out_linesize, 2, frame->nb_samples, AV_SAMPLE_FMT_S16, 0);
//                    swr_convert(swr_ctx, &out_buffer, frame->nb_samples,
//                                (const uint8_t**)frame->data, frame->nb_samples);
//
////                    av_freep(&out_buffer);
//                }
//            }
        }
//        av_packet_unref(packet);
    }

//    __android_log_print(ANDROID_LOG_INFO, "end thread", "thread successed");
    return JNI_TRUE;
}
JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_close_1RTSP(JNIEnv *env, jobject thiz, jobject surface) {
    avformat_close_input(&fmt_ctx);
    av_free(rgb_buffer);
    av_frame_free(&frame);
    av_frame_free(&frameRGB);
    av_packet_free(&packet);
    sws_freeContext(sws_ctx);

    avcodec_free_context(&codec_ctx);

    avformat_network_deinit();
    av_dict_free(&opts);
    av_dict_free(&codec_opts);

    if (nativeWindow) {
        ANativeWindow_release(nativeWindow);
        nativeWindow = nullptr;
    }


//    env->ReleaseStringUTFChars(rtsp_url_, rtsp_url);
    stop_requested = false;
    return JNI_TRUE;
}

static std::string response_data;

size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total = size * nmemb;
    std::string* response = (std::string*)userp;
    response->append((char*)contents, total);
    return total;
}

JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_start_1VLM(JNIEnv *env, jobject thiz, jstring ip) {

    const char* ip_cstr = env->GetStringUTFChars(ip, nullptr);
    __android_log_print(ANDROID_LOG_INFO, "IP", "%s", ip_cstr);
    CURL* curl = nullptr;
    CURLcode res;

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();

    std::string response_string;


    if (curl) {
        __android_log_print(ANDROID_LOG_INFO, "SERVER", "curl IN");
        struct curl_httppost* form = nullptr;
        struct curl_httppost* last = nullptr;

        // 加入 image 欄位 (MIME type 為 image/png)


        __android_log_print(ANDROID_LOG_INFO, "SERVER", "%s",temppath);

        curl_formadd(
                &form, &last,
                CURLFORM_COPYNAME, "image",              // 欄位名稱為 "image"
                CURLFORM_FILE, temppath,                 // 上傳本地檔案 temppath 指定的檔案
                CURLFORM_CONTENTTYPE, "image/png",       // MIME 類型是 image/png
                CURLFORM_END
        );

        curl_easy_setopt(curl, CURLOPT_URL, ip_cstr);
        curl_easy_setopt(curl, CURLOPT_HTTPPOST, form);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);

        res = curl_easy_perform(curl);
        curl_formfree(form);
        curl_easy_cleanup(curl);
    }
    curl_global_cleanup();

    __android_log_print(ANDROID_LOG_INFO, "SERVER", "[DEBUG] res = %d\n", res);

    if (res == CURLE_OK) {
        Json::Value root;
        Json::CharReaderBuilder builder;
        Json::CharReader* reader = builder.newCharReader();
        std::string errorStr;

        __android_log_print(ANDROID_LOG_INFO, "SERVER", "CURL 1");
        const char* jsonStart = response_string.c_str();
        const char* jsonEnd = jsonStart + response_string.size();
        __android_log_print(ANDROID_LOG_INFO, "SERVER", "CURL 2");
        if (reader->parse(jsonStart, jsonEnd, &root, &errorStr)) {


            __android_log_print(ANDROID_LOG_INFO, "SERVER", "CURL 3");
            const char* text = root["text"].asCString();
            __android_log_print(ANDROID_LOG_INFO, "SERVER", "CURL 4");
            const char* audio_b64 = root["audio_b64"].asCString();
            audio_b64_copy=audio_b64;
//            strncpy(audio_b64_copy, audio_b64,strlen(audio_b64) + 1);
            __android_log_print(ANDROID_LOG_INFO, "SERVER", "CURL 5");
            int sr = root["sr"].asInt();

            sr_copy=sr;

            __android_log_print(ANDROID_LOG_INFO, "SERVER", "CURL 6");

            __android_log_print(ANDROID_LOG_INFO, "SERVER", "[SERVER] text: %s\n",text);
            __android_log_print(ANDROID_LOG_INFO, "SERVER", "[SERVER] sr: %d\n",sr);

            if (audio_b64) {

//                strncpy(short_audio, audio_b64, 30);  // 顯示前 30 字元
                __android_log_print(ANDROID_LOG_INFO, "SERVER", "[SERVER] audio_b64: %s...\n",audio_b64);

            }
        } else {
//            __android_log_print(ANDROID_LOG_INFO, "SERVER", "[SERVER] audio_b64: %s...\n",short_audio);
            strncpy(errs, errorStr.c_str(), sizeof(errs) - 1);  // 拷貝成 const char*

            __android_log_print(ANDROID_LOG_INFO, "SERVER", "[ERROR] JSON parse failed: %s\n",errs);
            return JNI_FALSE;
//            __android_log_print(ANDROID_LOG_INFO, "SERVER", "[RAW] %s\n",response_buffer);

        }

        delete reader;
    }
    else {
        __android_log_print(ANDROID_LOG_INFO, "SERVER", "[ERROR] CURL failed");
        return JNI_FALSE;
    }
    return JNI_TRUE;
}

JNIEXPORT void JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_getCacheDir(JNIEnv *env, jobject thiz, jstring temppath_) {
    temppath = env->GetStringUTFChars(temppath_, nullptr);
}

JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_VLMsaveImage(JNIEnv *env, jobject thiz) {
    finish_saveimg=false;
    saveImage = true;
    return JNI_TRUE;
}

JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_getsaveImagestate(JNIEnv *env, jobject thiz) {
    if (finish_saveimg)
    {
        return JNI_TRUE;
    } else{
        return JNI_FALSE;
    }

}


JNIEXPORT jint JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_getsr(JNIEnv *env, jobject thiz) {
    return sr_copy;
}

JNIEXPORT jint JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_getBase64ChunkCount(JNIEnv *env, jobject thiz) {
    size_t len = strlen(audio_b64_copy);
    __android_log_print(ANDROID_LOG_INFO, "SERVER", "chunck return:%d",(int)(len + 4096 - 1) / 4096);
    __android_log_print(ANDROID_LOG_INFO, "SERVER","size_t len = %zu\n", len);
    return int((len + 4096 - 1) / 4096);
}
JNIEXPORT jbyteArray JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_getBase64Chunk(JNIEnv *env, jobject thiz, jint index) {
    int start = index * 4096;
    size_t len = strlen(audio_b64_copy);
    if (start >= len) return nullptr;

    size_t remain = len - (size_t)start;
    size_t size = remain > 4096 ? 4096 : remain;

    jbyteArray chunk = env->NewByteArray((int)size);
    env->SetByteArrayRegion(chunk, 0, (int)size, reinterpret_cast<const jbyte*>(audio_b64_copy + start));
    return chunk;
}

JNIEXPORT void JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_release_1all(JNIEnv *env, jobject thiz) {
    if (sws_ctx) {
        sws_freeContext(sws_ctx);
        sws_ctx = nullptr;
    }

// 釋放 RGB 緩衝區
    if (rgb_buffer) {
        av_free(rgb_buffer);
        rgb_buffer = nullptr;
    }

// 釋放 AVFrame
    if (frame) {
        av_frame_free(&frame);
        frame = nullptr;
    }
    if (frameRGB) {
        av_frame_free(&frameRGB);
        frameRGB = nullptr;
    }

// 釋放 AVPacket
    if (packet) {
        av_packet_free(&packet);
        packet = nullptr;
    }

// 關閉解碼器並釋放 CodecContext
    if (codec_ctx) {
        avcodec_free_context(&codec_ctx);
        codec_ctx = nullptr;
    }

// 關閉 AVFormatContext（RTSP連線）
    if (fmt_ctx) {
        avformat_close_input(&fmt_ctx);
        avformat_free_context(fmt_ctx);
        fmt_ctx = nullptr;
    }

// 清除 AVDictionary
    if (opts) {
        av_dict_free(&opts);
        opts = nullptr;
    }
    if (codec_opts) {
        av_dict_free(&codec_opts);
        codec_opts = nullptr;
    }

// 清除 OpenCV Mat（若使用 new/malloc 則也需釋放）
    final_rgba.release();

// 其他變數清理（視需求而定）
    video_stream_index = -1;
    codec_width = 0;
    codec_height = 0;
    packet_count = 0;
    finish_saveimg = false;
    saveImage = false;
    stop_requested = false;

    __android_log_print(ANDROID_LOG_INFO, "RELEASE", "release_all completed");
}

JNIEXPORT jint JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_getmax_1indecx(JNIEnv *env, jobject thiz) {
    __android_log_print(ANDROID_LOG_DEBUG, "max_index", "return_maxindex: %d",return_maxindex);
    return return_maxindex;
}

JNIEXPORT jint JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_getmax_1posindex(JNIEnv *env, jobject thiz) {
    __android_log_print(ANDROID_LOG_DEBUG, "pos_max_index", "return_posmaxindex: %d",return_pos_max_index);
    return return_pos_max_index;
}

JNIEXPORT jboolean JNICALL
Java_com_tencent_ncnnyolov7_NcnnYolov7_getvotingstate(JNIEnv *env, jobject thiz) {
    if (canget_vote)
    {
        canget_vote= false;
        return JNI_TRUE;
    }
    else
    {
        return JNI_FALSE;
    }
}

}







