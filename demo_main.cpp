/********************************************************************************************************************
* 版权信息：版权所有 (c) 杭州海康威视数字技术股份有限公司, 保留所有权利
*
* 文件名称：demo_main.c
* 摘    要：主函数 demo
*
* 当前版本：1.0.0
* 作    者：xuyiqiang5
* 日    期：2026-07-18
* 备    注：创建
********************************************************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <malloc.h>
#include <unistd.h>
#include <thread>
#include <vector>

// 平台 厂商
#include "plat_init.h"

// vca
#include "vca_base.h"

// icf
#include "ICF_Interface_v3.h"
#include "ICF_error_code_v3.h"
#include "ICF_type_v3.h"
#include "ICF_ToolInterface.h"

// 引擎
#include "alg_xsie_type.h"
#include "alg_xsie_lcd.h"

// demo
#include "demo_main.h"
#include "demo_common.h"

// 其他
#include "cJSON.h"
#include "plat_mem.h"
#include "hkann_lib.h"


// ICF日志输出回调函数
void ICF_LogCallback(void *arg, 
                     const char *modulename, 
                     ISFW_LOG_LEVEL_ENUM level, 
                     const char *filename, 
                     const int line, 
                     const char *str)
{
    // if (level == ISFW_LOG_LEVEL_DEBUG){
    //     // 二进制日志，默认全关，可通过等级区分，此时filename也会失效
    //     int dataSize = line;
    //     FILE* file = (FILE*)arg;
    //     fwrite(str, dataSize, 1, file);
    // }
    // else
    {
        // 文本日志
        printf("%s\n", str); // 回调里面不需要控制level，ICF内部已有控制
    }
}

FILE *fp_bin_log = NULL;

int Demo_ICF_Init(DEMO_MAIN_ARG_T   *pstMainArg)
{
    int                 nRet            = 0;
    ICF_INIT_HANDLE_V3 *pstInitHandle   = NULL;

    // 【初始化ICF日志库】
    // fp_bin_log = fopen(DEMO_BIN_LOG_PATH, "w+");
    ICF_COMMON_RES_PARAM resParam = { 0 };
    resParam.stLogParam.eLogLevel           = pstMainArg->stDemoParam.stDemoIcfInitParam.nLogLevel;
    resParam.stLogParam.pLogCbFunc          = ICF_LogCallback;      // 为空情况下ICF内部会调用printf输出日志
    // resParam.stLogParam.szModuleName        = "XSIE_OBD_HIB";    // 关键词筛选
    nRet = ICF_CommonResource_Init(&resParam);
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "ICF_CommonResource_Init err", nRet);

    // 【初始化ICF】
    ICF_INIT_PARAM_V3  stInitParam = { 0 };
    stInitParam.stConfigInfo.pAlgCfgPath            = DEMO_ICF_ALG_CFG_PATH;                // 算子配置json文件
    stInitParam.stConfigInfo.pTaskCfgPath           = DEMO_ICF_TASK_CFG_PATH;               // 任务图配置json文件
    stInitParam.stMemConfig.pMemSytemMallocInter    = (void*)MemPoolSystemMallocCallback;   // 内存申请函数，不同平台需改写
    stInitParam.stMemConfig.pMemSytemFreeInter      = (void*)MemPoolSystemFreeCallback;     // 内存释放函数，不同平台需改写

    pstInitHandle = pstMainArg->stDemoIcfHdl.pstInitHandle;

    nRet = ICF_Init_V2(&stInitParam, sizeof(stInitParam), pstInitHandle, sizeof(ICF_INIT_HANDLE_V3));
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "ICF_Init_V2 err", nRet);

    return ICF_SUCCESS;
}

int Demo_Engine_ModelCreate(DEMO_MAIN_ARG_T   *pstMainArg)
{
    int                     nRet                = 0;

    ICF_INIT_HANDLE_V3      *pstInitHandle      = NULL;
    ICF_MODEL_HANDLE_V3     *pstModelHandle     = NULL;
    ICF_CREATE_HANDLE_V3    *pstCreateHandle    = NULL;

    pstInitHandle       = pstMainArg->stDemoIcfHdl.pstInitHandle;
    pstModelHandle      = pstMainArg->stDemoIcfHdl.pstModelHandle;
    pstCreateHandle     = pstMainArg->stDemoIcfHdl.pstCreateHandle;

    // 1.【加载模型】
    ICF_MODEL_PARAM_V3      stModelParam    = {0};
    ICF_APP_PARAM_INFO_V3   stAppParam      = {0};
    ICF_ALG_PARAM_INFO_V3   stAlgParam      = {0};

    stAppParam.pAppParamCfgPath     = DEMO_XSIE_CFG_PATH;           // XSIE配置文件
    if(pstMainArg->nChannelId == DEMO_SIDE_CHANNEL_ID) // 侧路配置文件
    {
        stAppParam.pAppParamCfgPath = DEMO_XSIE_SIDE_CFG_PATH;
    }
    stAppParam.pHvaParamInfo        = &stAlgParam;

    stModelParam.nGraphType         = pstMainArg->nGraphType;                            // 业务图类型 与Task.json一致
    stModelParam.pInitHandle        = pstInitHandle->pInitHandle;   // 初始化句柄
    stModelParam.pAppParam          = &stAppParam;   // 初始化句柄

    stAppParam.stAppParamCfgBuff.pBuff = malloc(sizeof(XSIE_USER_PARAM));
    stAppParam.stAppParamCfgBuff.nBuffSize = sizeof(XSIE_USER_PARAM);
    XSIE_USER_PARAM *pstLcdUserParam = (XSIE_USER_PARAM *)stModelParam.pAppParam->stAppParamCfgBuff.pBuff;

    pstLcdUserParam->nLcdSwitch     = LCDSWITCH;        // LCD初始开关
    pstLcdUserParam->nAiobdSwitch   = AIOBDSWITCH;      // AIOBD初始开关
    pstLcdUserParam->nDeviceId      = 0;
    // if(pstMainArg->nChannelId == DEMO_SIDE_CHANNEL_ID)
    // {
    //     pstLcdUserParam->nLcdSwitch = 0;    // LCD初始开关
    //     pstLcdUserParam->nAiobdSwitch = 0;// AIOBD初始开关
    // }
 
    nRet = ICF_LoadModel_V2(&stModelParam, sizeof(stModelParam), pstModelHandle, sizeof(ICF_MODEL_HANDLE_V3));
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "ICF_LoadModel_V2 err", nRet);

    printf("ICF_LoadModel_V2 Success!\n");
    // 打印模型消耗的内存大小
    DEMO_IcfMemShow(&pstModelHandle->modelMemSize);

    free(stAppParam.stAppParamCfgBuff.pBuff);
    return ICF_SUCCESS;
}

int Demo_Engine_Create(DEMO_MAIN_ARG_T   *pstMainArg)
{
    int                     nRet                = 0;

    ICF_INIT_HANDLE_V3      *pstInitHandle      = NULL;
    ICF_MODEL_HANDLE_V3     *pstModelHandle     = NULL;
    ICF_CREATE_HANDLE_V3    *pstCreateHandle    = NULL;

    pstInitHandle       = pstMainArg->stDemoIcfHdl.pstInitHandle;
    pstModelHandle      = pstMainArg->stDemoIcfHdl.pstModelHandle;
    pstCreateHandle     = pstMainArg->stDemoIcfHdl.pstCreateHandle;

    // 1.【加载模型】
    ICF_MODEL_PARAM_V3      stModelParam    = {0};
    ICF_APP_PARAM_INFO_V3   stAppParam      = {0};
    ICF_ALG_PARAM_INFO_V3   stAlgParam      = {0};

    stAppParam.pAppParamCfgPath     = DEMO_XSIE_CFG_PATH;           // XSIE配置文件
    stAppParam.pHvaParamInfo        = &stAlgParam;

    stModelParam.nGraphType         = pstMainArg->nGraphType;                            // 业务图类型 与Task.json一致
    stModelParam.pInitHandle        = pstInitHandle->pInitHandle;   // 初始化句柄
    stModelParam.pAppParam          = &stAppParam;   // 初始化句柄

    stAppParam.stAppParamCfgBuff.pBuff = malloc(sizeof(XSIE_USER_PARAM));
    stAppParam.stAppParamCfgBuff.nBuffSize = sizeof(XSIE_USER_PARAM);
    XSIE_USER_PARAM *pstLcdUserParam = (XSIE_USER_PARAM *)stModelParam.pAppParam->stAppParamCfgBuff.pBuff;
    pstLcdUserParam->nDeviceId = 0;             // 设备ID
    pstLcdUserParam->nLcdSwitch = LCDSWITCH;    // LCD初始开关
    pstLcdUserParam->nAiobdSwitch = AIOBDSWITCH;// AIOBD初始开关
    // if(pstMainArg->nChannelId == 1)
    // {
    //     pstLcdUserParam->nLcdSwitch = 0;    // LCD初始开关
    //     pstLcdUserParam->nAiobdSwitch = 0;// AIOBD初始开关
    // }
 
    // 2.【创建通道】
    ICF_CREATE_PARAM_V3 stCreateParam = {0};
    stCreateParam.nGraphType      = pstMainArg->nGraphType;                                          // 业务图类型 与Task.json一致
    stCreateParam.pInitHandle     = pstInitHandle->pInitHandle;                 // 初始化句柄
    stCreateParam.modelHandle     = *(ICF_MODEL_HANDLE_V3 *)pstModelHandle;     // 模型句柄
    stCreateParam.nChannelID      = pstMainArg->nChannelId;                                          // 创建通道ID
    stCreateParam.nMaxFrameNum    = 1;                                          // 外部最大帧缓存数，用于优化输出缓存大小 0：不限制
    // stCreateParam.pIODumpPath     = "./output_tmp/";                         // 算子输入输出dump文件路径，用于验证一致性

    stCreateParam.pAppParam = &stAppParam;   // 初始化句柄

    nRet = ICF_Create_V2(&stCreateParam, sizeof(stCreateParam), pstCreateHandle, sizeof(ICF_CREATE_HANDLE_V3));
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "ICF_Create_V2 err", nRet);

    printf("ICF_Create_V2 Success!\n");
    // 打印算子句柄以及运行时消耗内存
    DEMO_IcfMemShow(&pstCreateHandle->createMemSize);

    free(stAppParam.stAppParamCfgBuff.pBuff);
    return ICF_SUCCESS;
}

int Demo_Engine_Destroy(DEMO_MAIN_ARG_T   *pstMainArg)
{
    int                     nRet                = 0;

    ICF_INIT_HANDLE_V3      *pstInitHandle      = NULL;
    ICF_MODEL_HANDLE_V3     *pstModelHandle     = NULL;
    ICF_CREATE_HANDLE_V3    *pstCreateHandle    = NULL;

    pstInitHandle       = pstMainArg->stDemoIcfHdl.pstInitHandle;
    pstModelHandle      = pstMainArg->stDemoIcfHdl.pstModelHandle;
    pstCreateHandle     = pstMainArg->stDemoIcfHdl.pstCreateHandle;

    // 1.【销毁通道】
    printf("ICF_Destroy_V2 start \n");
    nRet = ICF_Destroy_V2(pstCreateHandle, sizeof(ICF_CREATE_HANDLE_V3));
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "ICF_Destroy_V2 err", nRet);

    // 2.【销毁模型】 
    printf("ICF_UnloadModel_V2 \n");

    nRet = ICF_UnloadModel_V2(pstModelHandle, sizeof(ICF_MODEL_HANDLE_V3));
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "ICF_UnloadModel_V2 err", nRet);

    return ICF_SUCCESS;
}


int Demo_Engine_Finit(DEMO_MAIN_ARG_T   *pstMainArg)

{
    int                     nRet                = 0;

    ICF_INIT_HANDLE_V3      *pstInitHandle      = NULL;

    pstInitHandle       = pstMainArg->stDemoIcfHdl.pstInitHandle;

    // 1.反初始化引擎
    nRet = ICF_Finit_V2(pstInitHandle, sizeof(ICF_INIT_HANDLE_V3));
    DEMO_CHECK_ERR(ICF_SUCCESS != nRet, "ICF_Finit_V2 err", nRet);

    // 2.资源统一反初始化
    ICF_CommonResource_DeInit();

    if (1 == pstMainArg->stDemoParam.nSwitch)
    {
        Close_Result_File(pstMainArg);
    }

    if (NULL != fp_bin_log)
    {
        fclose(fp_bin_log);
    }

    return ICF_SUCCESS;
}

int DEMO_GetVersion()
{
    int           nRet            = ICF_SUCCESS;

    // 获取ICF版本号
    ICF_VERSION_V3  stIcfVersion= {0};
    nRet = ICF_GetVersion_V2(&stIcfVersion, sizeof(ICF_VERSION_V3));
    if (ICF_SUCCESS == nRet)
    {
        printf("ICF Version is %d %d %d, build time is %04d-%02d-%02d\n",
        stIcfVersion.nMajorVersion, stIcfVersion.nSubVersion, stIcfVersion.nRevisVersion,
        stIcfVersion.nVersionYear, stIcfVersion.nVersionMonth, stIcfVersion.nVersionDay);
    }
    
    return ICF_SUCCESS;
}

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
