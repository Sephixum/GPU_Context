#!/bin/bash

CC=gcc
CXX=g++
OUT=build/game

CFLAGS="-std=gnu23 -g \
    -Isrc \
    -Ivendor \
    -Ivendor/volk \
    -Ivendor/vma \
    -Ivendor/yalog"

LDFLAGS="-lglfw -lvulkan -lm -lstdc++"

mkdir -p build/vendor

# compile C++ vendors
$CXX -c vendor/vendor.cpp -o build/vendor/vendor.o \
    -Ivendor \
    -Ivendor/volk \
    -Ivendor/vma

# compile unity build
$CC src/main.c build/vendor/vendor.o -o $OUT \
    $CFLAGS $LDFLAGS

echo "done → $OUT"
