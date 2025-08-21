#include "EventLoop.h"
#include "Logger.h"
#include "Poller.h"
#include "Channel.h"

#include <sys/eventfd.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <memory>

//防止一个线程创建多个EventLoop，thread_local,使得每个线程中只有一个该指针的副本，使得线程创建eventloop对象后该指针指向它，只要其不为空则不会继续创建
__thread EventLoop* t_loopInThisThread = nullptr;

//定义默认的Poller IO复用接口的超时时间，10s
const int kPollTimeMs = 10000; 
//创建wakeupfd，用来notify唤醒subreactor处理新来的channel
int createEventFd()
{
    int evtfd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (evtfd < 0)
    {
        LOG_FATAL("event fd error:%d \n", errno);
    }
    return evtfd;
}

EventLoop::EventLoop()
    : looping_(false)
    , quit_(false)
    , callingPendingFunctors_(false)
    , threadId_(CurrentThread::tid())
    , poller_(Poller::newDefaultPoller(this))
    , wakeupFd_(createEventFd())
    , wakeupChannel_(new Channel(this, wakeupFd_))
{
    LOG_DEBUG("EventLoop created %p in thread %d \n", this, threadId_);
    if (t_loopInThisThread)
    {
        LOG_FATAL("Another EventLoop %p exists in this thread %d \n", t_loopInThisThread, threadId_);
    }
    else
    {
        t_loopInThisThread = this;
    }
    //设置wakeupfd的事件类型和发生事件后的事件回调
    wakeupChannel_->setReadCallback(std::bind(&EventLoop::handleRead, this));
    //每一个eventloop都将监听wakeupchannel的EPOLLIN读事件
    wakeupChannel_->enableReading();
}

EventLoop::~EventLoop()
{
    wakeupChannel_->disableAll();
    wakeupChannel_->remove();
    ::close(wakeupFd_);
    t_loopInThisThread = nullptr;
}

//开启事件循环
void EventLoop::loop()
{
    looping_ = true;
    quit_ = false;
    LOG_INFO("EventLoop %p start looping \n", this);

    while (!quit_)
    {
        activeChannels_.clear();
        //监听两类fd，一类是客户端client的fd，一类是wakeupfd
        pollReturnTime_ = poller_->poll(kPollTimeMs, &activeChannels_);
        for (Channel* channel : activeChannels_)
        {
            //Poller监听哪些channel发生了事件，并把事件上报给Eventloop，通知channel处理相应的事件
            channel->handleEvent(pollReturnTime_);
        }
        /**
         * IO线程的mainloop主要是监听新客户的连接（acceptor），生成对应的fd并使用channel来封装，，然后通知subloop来执行
         * mainloop会事先注册一个cb来供subloop执行，当唤醒subloop后，subloop就可以执行事先注册好的回调cb
         */
        dopendingFunctors();
    }
    LOG_INFO("EventLoop %p stop looping. \n", this);
    looping_ = false;
}
//退出事件循环 1。loop在当前线程中调用quit，正常退出；2.loop在其它线程调用而非本线程
void EventLoop::quit()
{
    quit_ = true;
    if(!isInLoopThread()) //在其它subloo中调用时，调用mainloop的quit时，会先唤醒mainloop然后再执行或者判定quit为false而退出mainloop
    {
        wakeup();
    }
}

//在当前loop中执行回调
void EventLoop::runInLoop(Functor cb)
{
    if (isInLoopThread()) //在当前线程中执行cb
    {
        cb();
    }
    else //在非当前线程中执行cb，需要唤醒loop中所在的线程执行cb
    {
        queueInLoop(cb);
    }
}
//把回调放入到队列中，在唤醒loop所在的thread来执行回调
void EventLoop::queueInLoop(Functor cb)
{
    {
        std::unique_lock<std::mutex> lock(mutex_);
        pendingFunctors_.emplace_back(cb);
    }

    //唤醒相应的需要执行上述回调操作的loop线程
    //callingPendingFunctors_意味着当前loop正在执行回调，但现在又新写了回调函数，则继续将阻塞的poll唤醒，继续执行回调
    if (!isInLoopThread() || callingPendingFunctors_)
    {   
        wakeup();
    }
}


void EventLoop::handleRead()
{
    uint64_t one = 1;
    ssize_t n = read(wakeupFd_, &one, sizeof one);
    if (n != sizeof one)
    {
        LOG_ERROR("EventLoop::handleRead() reads %li bytes instead of 8", n);
    }
}

//用来唤醒loop所在的线程, 向wakeupfd_写入数据， 则对应的线程就会被唤醒来执行对应的操作
void EventLoop::wakeup()
{
    uint64_t one = 1;
    ssize_t n = write(wakeupFd_, &one, sizeof one);
    if (n != sizeof one)
    {
        LOG_ERROR("EventLoop::wakeup() writes %lu bytes instead of 8 \n", n);
    }

}
//eventloop调用poller的方法
void EventLoop::updateChannel(Channel* channel)
{
    poller_->updateChannel(channel);
}
void EventLoop::removeChannel(Channel* channel)
{
    poller_->removeChannel(channel);
}
bool EventLoop::hasChannel(Channel* channel)
{
    return poller_->hasChannel(channel);
}
// 执行回调
void EventLoop::dopendingFunctors()
{
    std::vector<Functor> functors;
    callingPendingFunctors_ = true;
    
    {
        std::unique_lock<std::mutex> lock(mutex_);
        functors.swap(pendingFunctors_); //将喷丁Functors与functors交换，使得pendingFunctors_得到释放可以继续在mainreactor中获取其他回调操作
    }
    for (const Functor &functor : functors)
    {
        functor(); //执行当前loop中的回调操作
    }

    callingPendingFunctors_ = false;

}