#pragma once

#include "noncopyable.h"
#include "TimeStamp.h"

#include <functional>
#include <memory>

class EventLoop;

/**
 * Channel理解为通道，封装了sockfd和其感兴趣的事件，如EPOLLIN、EPOLLOUT事件
 * 还绑定了poller返回的具体事件
 * 一个线程含有一个EventLoop，一个EventLoop包含Epoll和channel，每个channel隶属于一个EventLoop
 * 每个EventLoop可以包含多个channel，而epoll可以监听多个channel的状态,一个EventLoop含有一个poller
*/
class Channel : noncopyable
{
    public:
        using EventCallback = std::function<void()>;
        using ReadEventCallback = std::function<void(TimeStamp)>;

        Channel(EventLoop *Loop, int fd);
        ~Channel();
        //fd得到poller通知以后，调用相应的回调方法来处理事件
        void handleEvent(TimeStamp receiveTime);

        //设置回调函数对象
        void setReadCallback(ReadEventCallback cb) {readCallback_ = std::move(cb);}
        void setCloseCallback(EventCallback cb) {closeCallback_ = std::move(cb);}
        void setWriteCallback(EventCallback cb) {writeCallback_ = std::move(cb);}
        void setErrorCallback(EventCallback cb) {errorCallback_ = std::move(cb);}

        //防止channel被手动remove掉，channel还在执行回调操作
        void tie(const std::shared_ptr<void>&);

        int fd() const {return fd_;}
        int events() const {return events_;}
        void set_revents(int revents) {revents_ = revents;}
        

        //设置fd相应的时间的状态，按位 置 可以或不可以
        void enableReading() {events_ |= kReadEvent; update(); }
        void disableReading() {events_ &= ~kReadEvent; update(); }
        void enableWriting() {events_ |= kWriteEvent; update(); }
        void disableWriting() {events_ &= ~kWriteEvent; update(); }
        void disableAll() {events_ = kNoneEvent; update(); }

        //返回fd当前的时间状态
        bool isNoneEvent() const {return revents_ == kNoneEvent;}
        bool isWriting() const {return revents_ == kWriteEvent; }
        bool isReading() const {return revents_ == kReadEvent; }

        int index() {return index_;}
        void set_index(int idx) {index_ = idx; }

        EventLoop* ownerLoop() {return loop_; }
        void remove();
    private:
        //当前fd感兴趣事件状态的描述
        static const int kNoneEvent;
        static const int kReadEvent;
        static const int kWriteEvent;

        EventLoop *loop_; //事件循环
        const int fd_;    //fd，Poller监听的对象
        int events_;      //注册fd_感兴趣的事件
        int revents_;     //poller返回的具体发生的事件
        int index_;

        //weak_ptr,shared_ptr,shared_from_this需要了解对应的使用信息？？？
        std::weak_ptr<void> tie_; //防止手动释放epoll后还在使用，监听资源的状态
        bool tied_;
    private:
        //因为channel通道里面能够获知fd最终发生的事件revents，所以它负责调用具体事件的回调操作
        ReadEventCallback readCallback_;
        EventCallback writeCallback_;
        EventCallback closeCallback_;
        EventCallback errorCallback_;

        void update();
        void handleEventWithGuard(TimeStamp receiveTime);

};