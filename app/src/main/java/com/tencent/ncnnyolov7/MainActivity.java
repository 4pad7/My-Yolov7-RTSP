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

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.PixelFormat;
import android.os.Bundle;
import android.util.Log;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.Surface;
import android.view.View;
import android.view.WindowManager;
import android.widget.AdapterView;
import android.widget.Button;
import android.widget.Spinner;
import android.util.DisplayMetrics;
import android.view.ViewGroup;
import java.nio.charset.StandardCharsets;
import android.util.Base64;
import android.media.MediaPlayer;

import java.io.File;
import java.io.FileDescriptor;
import java.io.FileOutputStream;
import java.io.IOException;

import android.support.v7.app.AppCompatActivity;

public class MainActivity extends Activity implements SurfaceHolder.Callback {

    //    static {
//        System.loadLibrary("ncnnyolov7"); // 載入你 native C++ 實作的 .so
//    }
//    private NcnnYolov7 ncnnyolov7 = new NcnnYolov7();
//    private Spinner spinnerModel;
//    private Spinner spinnerCPUGPU;
//    private int current_model = 0;
//    private int current_cpugpu = 0;
//
//    private static int CAM = 0;
//    private boolean success_rtsp=false;
//    private  boolean success_buffer=false;
//
//    String cachepath4MP="";
//    String cachepath4IM="";
//    private SurfaceView cameraView;
//    private static boolean saving_processing = false;
////    private String rtspUrl = "rtsp://192.168.25.1:8080"; // 填入你的 RTSP 串流位址
//    private String rtspUrl = "rtsp://192.168.50.182:554";
//    private boolean reloading=false;
//    boolean finish_save = false;
//    private String rtspUrl = "rtsp://192.168.1.1:554";
//    private boolean isConnecting = true;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
//        cachepath4IM = getCacheDir().getAbsolutePath() + "/temp.png";
//        cachepath4MP = getCacheDir().getAbsolutePath() + "/temp.mp3";
//        ncnnyolov7.getCacheDir(cachepath4IM);
//
//        Log.i("JNI", cachepath4MP );
//        Log.i("JNI", cachepath4IM );
//        Log.i("JNI", "Button" );
//
        setContentView(R.layout.main);
//        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
//        cameraView = (SurfaceView) findViewById(R.id.cameraview);
//        ViewGroup.LayoutParams params = cameraView.getLayoutParams();
//        DisplayMetrics metrics = getResources().getDisplayMetrics();
//        int screenWidth = metrics.widthPixels;
//        params.height = screenWidth * 9 / 16;
//        cameraView.setLayoutParams(params);
//        cameraView.getHolder().setFormat(PixelFormat.RGBA_8888); //丟到cameraview是RGBA格式
//        cameraView.getHolder().addCallback(this);
//
        Button buttonSwitchCamera = (Button) findViewById(R.id.buttonSwitchCamera);
//
        buttonSwitchCamera.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View arg0) {

//                int new_CAM = 1 - CAM;
//                buttonSwitchCamera.setEnabled(false);
//                Log.i("JNI", "Button Click" );
//                CAM = 1;
                Intent intent = new Intent(MainActivity.this, RTSP_stream.class);
                startActivity(intent);

            }
        });
    }


    @Override
    public void surfaceCreated(SurfaceHolder holder) {

    }
//    protected void onResume()
//    {
//        Log.e("MainActivity", "onResume in");
//        super.onResume();
//        reload();
//
//    }

//    private void reload()
//    {
////        stopRTSPThread();
//        reloading=true;
//        boolean ret_init = ncnnyolov7.loadModel(getAssets(), current_model, 1);
//        if (!ret_init)
//        {
//            Log.e("MainActivity", "ncnnyolov7 loadModel failed");
//        }
//        reloading=false;
////        startRTSPThread();
//
//    }

//    @Override
//    protected void onRestart()
//    {
//        super.onRestart();
//        reload();
//        success_rtsp = ncnnyolov7.init_RTSP(rtspUrl);
//
//    }
    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {

    }


    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {

    }
}
