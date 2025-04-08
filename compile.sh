#!/bin/bash

filepath=$(pwd)

TARGET=$(basename "$filepath")
TARGET_DIR=$(dirname "$filepath")

MODULE=$1

function compile(){
    if [ "$TARGET" = "build" ];then
        echo " build路径下 "
        rm * -rf
        cmake .. -DTARGET=$1
        make
    else
        echo " 不在build路径下 "
        rm build -r
        mkdir build
        cd build
        cmake .. -DTARGET=$1
        make
    fi
}

if [ -d "$filepath" ];then
    echo "module:$MODULE  filepath($filepath) exists"
    compile $MODULE
else
    echo "filepath:$filepath"
fi
