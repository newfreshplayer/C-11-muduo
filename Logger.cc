#include "Logger.h"
#include "TimeStamp.h"

#include <iostream>

//获取日志的实例对象
Logger& Logger::getInstance()
{
    static Logger logger;
    return logger;
};
//设置日志级别
void Logger::setLoglevel(int level)
{
    loglevel_ = level;
};
//写日志
void Logger::writeLog(std::string msg)
{
    switch (loglevel_)
    {
    case INFO:
        std::cout<< "[INFO]";
        break;
    case ERROR:
        std::cout<< "[ERROR]";
        break;
    case FATAL:
        std::cout<< "[FATAL]";
        break;
    case DEBUG:
        std::cout<< "[DEBUG]]";
        break;
    default:
        break;
    }
    //打印时间和msg
    std::cout << TimeStamp::now().toString() << ":" << msg << std::endl; 
};