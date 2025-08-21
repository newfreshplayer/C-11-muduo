#include "EventLoopThread.h"
#include "EventLoop.h"



EventLoopThread::EventLoopThread(const ThreadInitCallback &cb, const std::string &name)
    : loop_(nullptr)
    , existing_(false)
    , thread_(std::bind(&EventLoopThread::threadFunc, this), name)
    , cond_()
    , callback_(cb)
{

}
EventLoopThread::~EventLoopThread()
{
    existing_ = true;
    if (loop_ != nullptr)
    {
        loop_->quit();
        thread_.join();

    }
}

EventLoop* EventLoopThread::startLoop()
{
    thread_.start(); //启动底层新线程
    EventLoop* loop;
    {
        std::unique_lock<std::mutex> lock(mutex_);
        while(loop_ == nullptr)
        {
            cond_.wait(lock);
        }
        loop_ = loop;
    }
    return loop;
}
//下面方法在单独的新线程中执行
void EventLoopThread::threadFunc()
{
    EventLoop loop;//创建一个loop在之前的启动的线程中，one loop per thread
    if (callback_)
    {
        callback_(&loop);
    }

    {
        std::unique_lock<std::mutex> lock(mutex_);
        loop_ = &loop;
        cond_.notify_one();

    }
    loop.loop();
    std::unique_lock<std::mutex> lock(mutex_);
    loop_ = nullptr;
}