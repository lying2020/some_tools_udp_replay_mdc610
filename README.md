# some_tools

## 编译
``` shell 
cd ${path}
mkdir build
cd build
cmake ..
make -j8
````
## 运行
```shell
cd ${path}
cd bin
./eq-udpreplay -i lo -r -1 ${path_to_pcap}
```
## eq-udpreplay 参数说明
> -i 指定网卡
> 
> -r 播放次数，-1表示循环播放
> 
> -s 播放速度，默认不写为正常速度