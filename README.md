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
# 基本用法：回放 pcap 内所有 UDP payload 到本机 127.0.0.1:<pcap目的端口>
./eq-udpreplay -r -1 ${path_to_pcap}

# 指定用于发送组播流量的网卡（网卡名，不是 index），例如 lo/eth0/enp0s3
./eq-udpreplay -i eth0 -r -1 ${path_to_pcap}

# 同时把数据发到组播地址（用于联调/上板调试等场景）
./eq-udpreplay -i eth0 -m -r -1 ${path_to_pcap}

# 覆盖目的 IPv4：把原本 127.0.0.1 和（-m 时的）224.0.1.200 都替换为该 IP
./eq-udpreplay -ip 192.168.1.10 -r -1 ${path_to_pcap}
```
## eq-udpreplay 参数说明
> -i <iface> 指定发送组播流量使用的网卡（网卡名），用于设置 `IP_MULTICAST_IF`
> 
> -ip <ipv4> 覆盖目的 IPv4 地址：替换回放时内置的 `127.0.0.1`，以及 `-m` 分支内置的 `224.0.1.200`
> 
> -m 额外发送一份到组播地址（默认 `224.0.1.200:<pcap目的端口>`）
> 
> -b 开启 `SO_BROADCAST`（允许向广播地址发送；是否实际发广播取决于目的 IP）
> 
> -r <repeat> 播放次数，-1 表示循环播放
> 
> -s <speed> 播放速度倍率，默认 1（按 pcap 时间戳回放）
> 
> -c <millisec> 固定发包间隔（毫秒），设置后将忽略 pcap 时间戳
> 
> -t <ttl> 组播 TTL（`IP_MULTICAST_TTL`）
> 
> -l 开启组播 loopback（`IP_MULTICAST_LOOP`）