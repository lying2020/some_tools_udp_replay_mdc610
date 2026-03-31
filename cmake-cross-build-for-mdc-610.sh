#! /bin/bash -x

DIR=$(cd $(dirname $0) && pwd)

source ${DIR}/env-610.rc

if [ -d "${DIR}/build" ];then
    rm -rf build
    mkdir build
else
    mkdir build
fi

cd build
cmake -DCMAKE_TOOLCHAIN_FILE=${DIR}/mdc610.cmake \
      -DPCL_ROOT=${SYSROOT}/usr \
      -DPLAT_MDC610=ON \
      -Dacl_DIR=${SYSROOT}/usr/local/Ascend/runtime/cmake \
      -DNLopt_DIR=${SYSROOT}/usr/local/lib/cmake/nlopt \
      -DTHREADS_PREFER_PTHREAD_FLAG=ON \
       ..
make -j8    
    
