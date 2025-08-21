#include "Channel.h"
#include "EventLoop.h"
#include "Logger.h"

#include <sys/epoll.h>

const int Channel::kNoneEvent = 0;
const int Channel::kReadEvent = EPOLLIN | EPOLLPRI;
const int Channel::kWriteEvent  = EPOLLOUT;

Channel::Channel(EventLoop* Loop, int fd)
    : loop_(Loop)
    , fd_(fd)
    , events_(0)
    , revents_(0)
    , index_(-1)
    , tied_(false)
{
}

Channel::~Channel() 
{
}
//在TcpConnection时会调用 ,有强智能指针指定，该对象就不会被销毁
//当用户将Tcpconnection Remove掉后，则该方法可以不执行回调，即不会发生错误
void Channel::tie(const std::shared_ptr<void>& obj)
{
    tie_ = obj;
    tied_ = true;
}

/**
 * 当改变Channel所表示的fd的events事件后，update负责在poller里面更改fd相应的时间epoll_ctl
 * EventLoop => ChannelList Poller，后者互不所属，通过EventLoop来执行事件在二者间的关联关系
*/
void Channel::update()
{
    //通过Channel所属的EventLoop,调用poller的相应方法，注册fd的events事件
    loop_->updateChannel(this);//this指当前的对象（Channel）
}

void Channel::remove()
{
    loop_->removeChannel(this);
}

void Channel::handleEvent(TimeStamp receiveTime)
{
    if(tied_)
    {
        std::shared_ptr<void> guard = tie_.lock();
        if (guard)
        {
            handleEventWithGuard(receiveTime);
        }
    }
    else
    {
        handleEventWithGuard(receiveTime);
    }
}
//根据poller通知的channel发生的具体事件，由channel负责调用具体的回调操作
void Channel::handleEventWithGuard(TimeStamp receiveTime)
{
    LOG_INFO("channel handleEvent revents:%d\n", revents_);
    if((revents_ & EPOLLHUP) && !(revents_ & EPOLLIN)) //当socket关闭写端时，会有EPOLLHUP
    {
        if (closeCallback_)
        {
            closeCallback_();
        }
    }
    if(revents_ & EPOLLERR)
    {
        if(errorCallback_)
        {
            errorCallback_();
        }
    }
    if(revents_ & (EPOLLIN | EPOLLPRI))
    {
        if(readCallback_)
        {
            readCallback_(receiveTime);
        }
    }
    if(revents_ & EPOLLOUT)
    {
        if(writeCallback_)
        {
            writeCallback_();
        }
    }
}