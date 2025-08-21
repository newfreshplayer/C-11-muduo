#pragma once

#include <string>

#include "noncopyable.h"

/**
 * 对于用户而言，无需知道具体的实现过程，创建实例，设置水平等；
 * 使用宏来包含四种日志级别，使得用户可以直接使用；
 * 使用格式为：以LOG_INFO为例，LOG_INFO("%s，%d"，args1, args2)
*/

#define LOG_INFO(LogmsgFormat, ...)\
    do \
    { \
        Logger &logger = Logger::getInstance(); \
        logger.setLoglevel(INFO); \
        char buf[1024] = {0}; \
        snprintf(buf, 1024, LogmsgFormat, ##__VA_ARGS__); \
        logger.writeLog(buf); \
    }while(0)
//后面的参数是系统定义的参数，用于获取可变参数列表,##__VA_ARGS__
#define LOG_ERROR(LogmsgFormat, ...)\
    do \
    { \
        Logger &logger = Logger :: getInstance(); \
        logger.setLoglevel(ERROR); \
        char buf[1024] = {0}; \
        snprintf(buf, 1024, LogmsgFormat, ##__VA_ARGS__); \
        logger.writeLog(buf); \
    }while(0)

#define LOG_FATAL(LogmsgFormat, ...)\
    do \
    { \
        Logger &logger = Logger::getInstance(); \
        logger.setLoglevel(FATAL); \
        char buf[1024] = {0}; \
        snprintf(buf, 1024, LogmsgFormat, ##__VA_ARGS__); \
        logger.writeLog(buf); \
    }while(0)
#ifdef MUDEBUG
#define LOG_DEBUG(LogmsgFormat, ...)\
    do \
    { \
        Logger &logger = Logger :: getInstance(); \
        logger.setLoglevel(DEBUG); \
        char buf[1024] = {0}; \
        snprintf(buf, 1024, LogmsgFormat, ##__VA_ARGS__); \
        logger.writeLog(buf); \
        exit(-1); \
    }while(0)
#else
    #define LOG_DEBUG(LogmsgFormate, ...)
#endif

// 定义日志的级别 INFO ERROR FATAL DEBUG
enum LogLevel
{
    INFO, //普通信息
    ERROR, //错误信息
    FATAL, //致命错误，直接exit程序
    DEBUG, //调试信息
};

//输出一个日志类
class Logger : noncopyable
{
    public:
        //获取日志的实例对象
        static Logger& getInstance();
        //设置日志级别
        void setLoglevel(int level);
        //写日志
        void writeLog(std::string msg);

    private:
        Logger(){}; //私有构造
    private:
        int loglevel_;  //日志级别
};
