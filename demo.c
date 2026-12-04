
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <malloc.h>
#include <unistd.h>
#include <thread>
#include <vector>


int main(int argc, char *argv[])
{
    int                     nRet            = ICF_SUCCESS;

    DEMO_MAIN_ARG_T         stMainArgSingal       = {0};
    std::thread             cInPutDataThread[DEMO_MAX_CHANNEL_NUM]       = { };

    stMainArgSingal.nGraphType = TASK_MAIN_CHANNEL_GRAPH;

    // 1. 平台初始化
    nRet = Plat_Init(&stMainArgSingal);
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "Plat_Init error", nRet);

    // 引擎版本打印
    nRet = DEMO_GetVersion();
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "DEMO_GetVersion err", nRet);

    // 1.demo 参数解析
    nRet = Demo_param_parse(DEMO_PARAM_JSON_PATH, &stMainArgSingal);
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "Demo_param_parse err", nRet);

    DEMO_MAIN_ARG_T         stMainArg[DEMO_MAX_CHANNEL_NUM]       = {0};

    // 2.ICF初始化
    ICF_INIT_HANDLE_V3      stInitHandle    = {0};
    ICF_MODEL_HANDLE_V3     stModelHandle[DEMO_MAX_CHANNEL_NUM]   = {0}; 
    ICF_CREATE_HANDLE_V3    stCreateHandle[DEMO_MAX_CHANNEL_NUM]  = {0};

    stMainArgSingal.stDemoIcfHdl.pstInitHandle = &stInitHandle;

    nRet = Demo_ICF_Init(&stMainArgSingal);
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "Demo_ICF_Init error", nRet);
    
    // 为每个通道创建独立的配置
    for(int i = 0; i < stMainArgSingal.nChannelNum; i++)
    {
        // 复制基础配置
        stMainArg[i] = stMainArgSingal;

        if(i == DEMO_SIDE_CHANNEL_ID) // 两个通道对应两个GraphType，不然不会创建两个模型句柄
        {
            stMainArg[i].nGraphType = TASK_SIDE_CHANNEL_GRAPH;
        }
        
        // 清零 stAllocMemTab
        memset(&stMainArg[i].stAllocMemTab, 0, sizeof(ICF_MEM_TAB_V3));
        
        // 设置独立的句柄指针
        stMainArg[i].stDemoIcfHdl.pstInitHandle    = &stInitHandle;
        stMainArg[i].stDemoIcfHdl.pstModelHandle   = &stModelHandle[i];
        stMainArg[i].stDemoIcfHdl.pstCreateHandle  = &stCreateHandle[i];
        stMainArg[i].nChannelId = i;

        // 每个通道读取各自的数据目录
        // 通道0读取 data/input/ch1，通道1读取 data/input/ch2
        memset(stMainArg[i].stDemoParam.ImgPath, 0, DEMO_MAX_STR_LEN);
        if(i == DEMO_MAIN_CHANNEL_ID)
        {
            snprintf(stMainArg[i].stDemoParam.ImgPath, DEMO_MAX_STR_LEN, "%s", DEMO_CH1_INPUT_PATH);
        }
        else if(i == DEMO_SIDE_CHANNEL_ID)
        {
            snprintf(stMainArg[i].stDemoParam.ImgPath, DEMO_MAX_STR_LEN, "%s", DEMO_CH2_INPUT_PATH);
        }
        printf("Channel %d ImgPath:%s\n", i, stMainArg[i].stDemoParam.ImgPath);

        printf("Channel %d procModel:%d\n", i, stMainArg[i].stDemoParam.nProcMode);

        do
        {
            nRet = Demo_Engine_ModelCreate(&stMainArg[i]);
            DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "Demo_Engine_ModelCreate error", nRet);
    
            // 4.引擎创建
            nRet = Demo_Engine_Create(&stMainArg[i]);
            DEMO_CHECK_BREAK(ICF_SUCCESS != nRet, "Demo_Engine_Create err", nRet);

            // 引擎回调设置
            nRet = Demo_Engine_SetCallBack(&stMainArg[i]);
            DEMO_CHECK_BREAK(ICF_SUCCESS != nRet, "Demo_Engine_SetCallBack err", nRet);
            
            // 5.引擎配置
            nRet = Demo_Engine_SetConfig(&stMainArg[i]);
            DEMO_CHECK_BREAK(ICF_SUCCESS != nRet, "Demo_Engine_SetConfig err", nRet);
            
            printf("Channel %d created successfully\n", i);
        }while(0);
    }

    do
    {
        // // 启动所有通道的处理线程
        for(int nChIdx = 0; nChIdx < stMainArgSingal.nChannelNum; nChIdx++)
        {
            printf("Starting thread for channel %d\n", nChIdx);
            cInPutDataThread[nChIdx] = std::thread(Demo_Decode_process, &stMainArg[nChIdx], nChIdx);
        }

        // 等待处理完成
        std::this_thread::sleep_for(std::chrono::seconds(10));

        // 等待所有线程结束
        for(int nChIdx = 0; nChIdx < stMainArgSingal.nChannelNum; nChIdx++)
        {
            if (cInPutDataThread[nChIdx].joinable())
            {
                printf("Joining thread for channel %d\n", nChIdx);
                cInPutDataThread[nChIdx].join();
                printf("Thread for channel %d joined\n", nChIdx);
            }
        }

        // 销毁所有通道
        for(int nChIdx = 0; nChIdx < stMainArgSingal.nChannelNum; nChIdx++)
        {
            nRet = Demo_Engine_Destroy(&stMainArg[nChIdx]);
            if(ICF_SUCCESS != nRet)
            {
                printf("Demo_Engine_Destroy failed for channel %d, error: 0x%x\n", nChIdx, nRet);
            }
        }

    } while (0);

    // 8.引擎反初始化
    printf("Engine Finit\n");
    nRet = Demo_Engine_Finit(&stMainArgSingal);
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "Demo_Engine_Finit err", nRet);

    // 9.设备资源释放
    nRet = Plat_Finit(&stMainArgSingal);
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "Plat_Finit error", nRet);

    return ICF_SUCCESS;
}
