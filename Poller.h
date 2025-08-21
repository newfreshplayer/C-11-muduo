#pragma once

#include "noncopyable.h"
#include "TimeStamp.h"

#include <vector>
#include <unordered_map>

class Channel;
class EventLoop;
//muduo库中多路事件分发器的核心IO复用模块
class Poller : noncopyable
{
    public:
        using ChannelList = std::vector<Channel*>;

        Poller(EventLoop* loop);
        virtual ~Poller();

        //给所有的IO复用保留统一的接口
        virtual TimeStamp poll(int timeoutMs, ChannelList *activeChannels) = 0;
        virtual void updateChannel (Channel* channels) = 0;
        virtual void removeChannel(Channel* channels) = 0;

        //判断参数channel是否在当前的poller中
        bool hasChannel(Channel* channels) const;

        //事件循环可以通过该接口获取默认的IO复用的具体实现
        static Poller* newDefaultPoller(EventLoop* loop);
    protected:
        //map的key：sockfd， values：sockfd所属的通道类型
        using ChannelMap = std::unordered_map<int, Channel*>;
        ChannelMap channels_;
    private:
        EventLoop *owerLoop_;//Poller所属的事件循环EventLoop

};