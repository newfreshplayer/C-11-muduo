#pragma once

/* * 
 * 继承noncopyable后，对应的派生类方法可以正常进行构造和析构；
 * 派生类对象无法进行赋值和拷贝操作。
 */


class noncopyable
{
    public:
        noncopyable(const noncopyable&) = delete; //拷贝构造
        void operator=(const noncopyable&) = delete; //赋值操作
    protected:                      //派生类对象可以访问而外部无法访问的方法
        noncopyable() = default; //默认构造和析构
        ~noncopyable() = default;
};