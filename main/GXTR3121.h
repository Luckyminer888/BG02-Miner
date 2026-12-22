#ifndef GXTR3121_H_
#define GXTR3121_H_

#include "i2c_lucky.h"

esp_err_t GXTR3121_init(void);//初始化，开启扩展模式
esp_err_t GXTR3121_shutdown(void);//关断模式
float GXTR3121_temp_local(void);//本地温度
float GXTR3121_temp_remote1(void);//远程一温度
float GXTR3121_temp_remote2(void);//远程二温度
#endif
