#pragma once

#include "noncopyable.h"
#include "TimeStamp.h"
#include "CurrentThread.h"

#include <functional>
#include <vector>
#include <atomic>
#include <sys/types.h>
#include <memory>
#include <mutex>

class Channel;
class Poller;

//时间循环类，主要包含了两大模块Poller（Epoll的抽象）和Channel
class EventLoop
{
    public:
        using Functor = std::function<void()>;

        EventLoop();
        ~EventLoop();
        //开启事件循环
        void loop();
        //退出事件循环
        void quit();

        TimeStamp pollReturnTimes() {return pollReturnTime_;}
        //在当前loop中执行回调
        void runInLoop(Functor cb);
        //把回调放入到队列中，在唤醒loop所在的thread来执行回调
        void queueInLoop(Functor cb);
        //用来唤醒loop所在的线程
        void wakeup();
        //eventloop调用poller的方法
        void updateChannel(Channel* channel);
        void removeChannel(Channel* channel);
        bool hasChannel(Channel* channel);
        //判断eventloop是否在自己的线程里面
        bool isInLoopThread() const {return threadId_ == CurrentThread::tid(); }
    private:
        void handleRead(); //wake up
        void dopendingFunctors(); // 执行回调

        using ChannelList = std::vector<Channel*>;

        std::atomic_bool looping_; //原子操作(最小操作对象？)，通过CAS实现
        std::atomic_bool quit_; //退出loop循环
        
        const pid_t threadId_; //记录当前线程所属的线程Id
        TimeStamp pollReturnTime_; //poller返回事件发生的channels的时间
        std::unique_ptr<Poller> poller_; //eventloop管理的poller

        int wakeupFd_; //当mainloop获取一个新用户的channel，通过轮询算法来选择一个subloop（thread），通过该成员唤醒subloop处理channel（eventfd函数来唤醒线程，高效）
        std::unique_ptr<Channel> wakeupChannel_;

        ChannelList activeChannels_;

        std::atomic_bool callingPendingFunctors_; //标识当前loop是否有需要执行的回调操作
        std::vector<Functor> pendingFunctors_; //存储loop需要执行的所有的回调操作
        std::mutex mutex_; //互斥锁。用来保护上述的vector容器的线程安全操作

    
};