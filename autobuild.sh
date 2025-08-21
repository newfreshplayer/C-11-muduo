#!/bin/bash
# set -e

# BUILD_DIR="$(pwd)/build"
# LIB_DIR="$(pwd)/lib"

# # 创建 build 目录
# mkdir -p "$BUILD_DIR"
# rm -rf "$BUILD_DIR"/*

# # 编译
# cd "$BUILD_DIR"
# cmake ..
# make -j$(nproc)

# # 回到项目根目录
# cd ..

# # 安装头文件和库（需要 root 权限）
# mkdir -p /usr/include/mymuduo
# for header in *.h; do
#     [ -e "$header" ] || continue   # 防止没有 .h 文件时报错
#     sudo cp "$header" /usr/include/mymuduo/
# done

# sudo cp "$LIB_DIR"/libmymuduo.so /usr/lib/
# sudo ldconfig
set -e
#如果没有build目录，则创建该目录
if [ ! -d `pwd`/build ]; then
    mkdir `pwd`/build
fi

rm -rf `pwd`/build/*

cd `pwd`/build && 
    cmake .. &&
    make 

#回到项目根目录
cd ..

#把头文件拷贝到/usr/include/mymuduo下。so库拷贝到/usr/lib下
if [ ! -d usr/include/mymuduo ]; then
    sudo mkdir usr/include/mymuduo
fi

for header in 'ls *.h'
do
    cp $header /usr/include/mymuduo
done

cp `pwd`/lib/libmymuduo.so /usr/lib

ldconfig