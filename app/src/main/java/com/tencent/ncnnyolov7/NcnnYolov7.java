// Tencent is pleased to support the open source community by making ncnn available.
//
// Copyright (C) 2021 THL A29 Limited, a Tencent company. All rights reserved.
//
// Licensed under the BSD 3-Clause License (the "License"); you may not use this file except
// in compliance with the License. You may obtain a copy of the License at
//
// https://opensource.org/licenses/BSD-3-Clause
//
// Unless required by applicable law or agreed to in writing, software distributed
// under the License is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
// CONDITIONS OF ANY KIND, either express or implied. See the License for the
// specific language governing permissions and limitations under the License.

package com.tencent.ncnnyolov7;

import android.content.res.AssetManager;
import android.view.Surface;

public class NcnnYolov7
{
    public native boolean loadModel(AssetManager mgr, int modelid, int cpugpu);
    public native boolean openCamera(int facing);
    public native boolean closeCamera();
    public native boolean setOutputWindow(Surface surface);


    public native boolean init_RTSP(String rtspUrl_);
    public native boolean init_buffer(Surface surface);
    //public native void stopRTSPProcessing();
    public native boolean start_RTSP (Surface surface);

    public native boolean close_RTSP(Surface surface);

    public native boolean start_VLM(String IP);

    public native boolean VLMsaveImage();
    public native boolean getsaveImagestate();
    public native void getCacheDir(String temppath);

    public native int getBase64ChunkCount();
    public native byte[] getBase64Chunk(int index);

    public native void release_all();
    public native int getmax_indecx();
    public native int getmax_posindex();
    public native boolean getvotingstate();
    public native int getsr();
    static {
        System.loadLibrary("ncnnyolov7");
    }

}
