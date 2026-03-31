/*************************************************************************************
 *  Copyright (c) 2021, YIKONGZHIJIA					     	                     *
 *  All rights reserved.											   	             *
 *                                                                                   *
 *  @file     Example.h                                                              *
 *  @brief    对文件的简述                                                             *
 *  Details.                                                                         *
 *                                                                                   *
 ************************************************************************************/

#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <pcap/pcap.h>
#include <cstring>
#include <iostream>
#include <vector>
#include "RawPacket.h"
#include "Packet.h"
#include "PcapFileDevice.h"
#include "PcapPlusPlusVersion.h"
#include "SystemUtils.h"
#include "IPv4Layer.h"
#include "Layer.h"
#include "GeneralUtils.h"
#include "EthLayer.h"
#include "UdpLayer.h"
#include "PayloadLayer.h"
#include "IPReassembly.h"
#include "thread"
#include "Logger.h"
#include <termios.h>

#define NANOSECONDS_PER_SECOND 1000000000L

std::string getTimeString(timespec time) {
  struct ::tm tm_time_;
  char tmbuf[64];
  time_t nowtime = time.tv_sec * 1000000 + time.tv_nsec / 1000;
  double now = nowtime * 0.000001;
  time_t timestamp = static_cast<time_t>(now);
  struct tm *nowtm = NULL;
  nowtm = localtime_r(&timestamp, &tm_time_);
  uint32_t usecs = static_cast<uint32_t>((now - timestamp) * 1000000);
  strftime(tmbuf, sizeof(tmbuf), "%Y-%m-%d %H:%M:%S", nowtm);
  return std::string(tmbuf) + "." + std::to_string(usecs);
}

termios orig_flags;
fd_set stdin_fdset;
int maxfd;
bool terminal_modified = false;

void SetupTerminal() {
  if (terminal_modified)
    return;

  const int fd = fileno(stdin);
  termios flags{};
  tcgetattr(fd, &orig_flags);
  flags = orig_flags;
  flags.c_lflag &= ~ICANON;      // set raw (unset canonical modes)
  flags.c_cc[VMIN] = 0;         // i.e. min 1 char for blocking, 0 chars for non-blocking
  flags.c_cc[VTIME] = 0;         // block if waiting for char
  tcsetattr(fd, TCSANOW, &flags);

  FD_ZERO(&stdin_fdset);
  FD_SET(fd, &stdin_fdset);
  maxfd = fd + 1;
  terminal_modified = true;
}

void RestoreTerminal() {
  if (!terminal_modified)
    return;

  const int fd = fileno(stdin);
  tcsetattr(fd, TCSANOW, &orig_flags);
  terminal_modified = false;
}

int ReadCharFromStdin() {

  fd_set testfd = stdin_fdset;

  timeval tv;
  tv.tv_sec = 0;
  tv.tv_usec = 0;
  if (select(maxfd, &testfd, nullptr, nullptr, &tv) <= 0)
    return EOF;
  return getc(stdin);
}

int main(int argc, char *argv[]) {
  int ifindex = 0;
  int loopback = 0;
  double speed = 1;
  int interval = -1;
  int repeat = 1;
  int ttl = -1;
  int broadcast = 1;
  bool need_stop = false;
  bool send_to_mdc = false;
  bool has_override_ip = false;
  in_addr override_ip_addr{};
  std::string inputPcapFileName;

  // NOTE: getopt() cannot parse "-ip <addr>" (it conflicts with "-i").
  // To keep existing option parsing intact, strip "-ip <addr>" manually first.
  std::vector<char *> filtered_argv;
  filtered_argv.reserve(static_cast<size_t>(argc));
  filtered_argv.push_back(argv[0]);
  for (int ai = 1; ai < argc; ai++) {
    if (strcmp(argv[ai], "-ip") == 0) {
      if (ai + 1 >= argc) {
        std::cerr << "option -ip requires an IPv4 address argument" << std::endl;
        return 1;
      }
      if (inet_pton(AF_INET, argv[ai + 1], &override_ip_addr) != 1) {
        std::cerr << "invalid IPv4 address for -ip: " << argv[ai + 1] << std::endl;
        return 1;
      }
      has_override_ip = true;
      ai++;  // skip ip string
      continue;
    }
    filtered_argv.push_back(argv[ai]);
  }
  int filtered_argc = static_cast<int>(filtered_argv.size());
  char **filtered_argv_data = filtered_argv.data();

  int opt;
  optind = 1;
  while ((opt = getopt(filtered_argc, filtered_argv_data, "i:bls:c:r:t:m::")) != -1) {
    switch (opt) {
      case 'i':ifindex = if_nametoindex(optarg);
        if (ifindex == 0) {
          std::cerr << "if_nametoindex: " << strerror(errno) << std::endl;
          return 1;
        } else {
          std::cout << optarg << " ,index: " << ifindex << std::endl;
        }
        break;
      case 'l':loopback = 1;
        break;
      case 's':speed = std::stod(optarg);
        if (speed < 0) {
          std::cerr << "speed must be positive" << std::endl;
        }
        break;
      case 'c':interval = std::stoi(optarg);
        if (interval < 0) {
          std::cerr << "interval must be non-negative integer" << std::endl;
          return 1;
        }
        break;
      case 'r':repeat = std::stoi(optarg);
        if (repeat != -1 && repeat <= 0) {
          std::cerr << "repeat must be positive integer or -1" << std::endl;
          return 1;
        }
        break;
      case 't':ttl = std::stoi(optarg);
        if (ttl < 0) {
          std::cerr << "ttl must be non-negative integer" << std::endl;
          return 1;
        }
        break;
      case 'b':broadcast = 1;
        break;
      case 'm': send_to_mdc = true;
        break;
      default:goto usage;
    }
  }

  if (optind >= filtered_argc) {
    usage:
    std::cerr
        << "usage: udpreplay [-i iface] [-l] [-s speed] [-c millisec] [-r "
           "repeat] [-t ttl] "
           "pcap\n"
           "\n"
           "  -i iface    interface to send packets through\n"
           "  -ip ipv4    override destination IPv4 (replaces multicast/broadcast dst IPs)\n"
           "  -l          enable loopback\n"
           "  -c millisec constant milliseconds between packets\n"
           "  -r repeat   number of times to loop data (-1 for infinite loop)\n"
           "  -s speed    replay speed relative to pcap timestamps\n"
           "  -t ttl      packet ttl\n"
           "  -b          enable broadcast (SO_BROADCAST)"
           "  -m          also send to mdc for debug"
        << std::endl;
    return 1;
  }

  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd == -1) {
    std::cerr << "socket: " << strerror(errno) << std::endl;
    return 1;
  }

  if (ifindex != 0) {
    ip_mreqn mreqn;
    memset(&mreqn, 0, sizeof(mreqn));
    mreqn.imr_ifindex = ifindex;
    if (setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &mreqn, sizeof(mreqn)) == -1) {
      std::cerr << "setsockopt: " << strerror(errno) << std::endl;
      return 1;
    }
  }

  if (loopback != 0) {
    if (setsockopt(fd, IPPROTO_IP, IP_MULTICAST_LOOP, &loopback, sizeof(loopback)) == -1) {
      std::cerr << "setsockopt: " << strerror(errno) << std::endl;
      return 1;
    }
  }

  if (broadcast != 0) {
    if (setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) == -1) {
      std::cerr << "setsockopt: " << strerror(errno) << std::endl;
      return 1;
    }
  }

  if (ttl != -1) {
    if (setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl)) == -1) {
      std::cerr << "setsockopt: " << strerror(errno) << std::endl;
      return 1;
    }
  }

  timespec deadline = {};
  if (clock_gettime(CLOCK_MONOTONIC, &deadline) == -1) {
    std::cerr << "clock_gettime: " << strerror(errno) << std::endl;
    return 1;
  }
  SetupTerminal();

  // optind is for filtered argv, so use filtered_argv_data here too
  if (optind >= filtered_argc) {
    goto usage;
  }
  inputPcapFileName = filtered_argv_data[optind];

  pcpp::RawPacket rawPacket;

  pcpp::IPReassembly ipReassembly;
  pcpp::IPReassembly::ReassemblyStatus status;
  static int loop_cnt = 0;

  pcpp::Logger::getInstance().enableLogs();

  for (int i = 0; repeat == -1 || i < repeat; i++) {
    timespec start = {-1, -1};
    timespec pcap_start = {-1, -1};

    std::shared_ptr<pcpp::PcapFileReaderDevice>
        reader = std::make_shared<pcpp::PcapFileReaderDevice>(inputPcapFileName);  // NOLINT
    if (!reader->open()) {
      std::cerr << "Error opening input pcap file" << std::endl;
    }

    // std::string filter = "ip host 192.168.11.200 || 192.168.11.201 || 192.168.11.203 || 192.168.11.202";
    // std::string filter = "ip host 192.168.11.200 or 192.168.11.201 or 192.168.11.203 or 192.168.11.202";
    // std::string filter = "";
       std::string filter = "ip and udp";
    // std::string filter = "vlan and udp";
    // set a filter if provided
    if (!filter.empty()) {
      if (!reader->setFilter(filter)) {
        std::cerr << "Couldn't set filter '" << filter << "' " << std::endl;
      }
    }
    std::cout << "start time: " << getTimeString(start) << " ,pcap name: " << inputPcapFileName << std::endl;
    std::cout << "You can Hit enter to toggle paused" << std::endl;
    while (reader->getNextPacket(rawPacket)) {
      switch (ReadCharFromStdin()) {
        case EOF:
          // std::cout << "ReadCharFromStdin eof" << std::endl;
          break;
        default:std::cout << "read char from stdin default" << std::endl;
          need_stop = !need_stop;
      }
      if (need_stop) {
        std::cout << "enter udp replay stop mode" << std::endl;
        while (ReadCharFromStdin() == EOF) {
          usleep(100);
        }
        need_stop = !need_stop;

        start = {-1, -1};
        pcap_start = {-1, -1};

        std::cout << "exit udp replay stop mode" << std::endl;
      }

      if (start.tv_nsec == -1) {
        if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {
          std::cerr << "clock_gettime: " << strerror(errno) << std::endl;
          return 1;
        }
        pcap_start.tv_sec = rawPacket.getPacketTimeStamp().tv_sec;
        pcap_start.tv_nsec = rawPacket.getPacketTimeStamp().tv_nsec;
      }

      if (interval != -1) {
        deadline.tv_sec += interval / 1000L;
        deadline.tv_nsec += (interval * 1000000L) % NANOSECONDS_PER_SECOND;
      } else {
        // Next packet deadline = start + (packet ts - first packet ts) * speed
        if (rawPacket.getPacketTimeStamp().tv_sec < pcap_start.tv_sec
            or (rawPacket.getPacketTimeStamp().tv_sec == pcap_start.tv_sec
            and rawPacket.getPacketTimeStamp().tv_nsec < pcap_start.tv_nsec)) {
          continue;
        }
        uint64_t delta =
            (rawPacket.getPacketTimeStamp().tv_sec - pcap_start.tv_sec) * NANOSECONDS_PER_SECOND +
                (rawPacket.getPacketTimeStamp().tv_nsec - pcap_start.tv_nsec);  // Note PCAP_TSTAMP_PRECISION_NANO
        if (speed != 1.0) {
          delta *= speed;
        }
        deadline = start;
        deadline.tv_sec += delta / NANOSECONDS_PER_SECOND;
        deadline.tv_nsec += delta % NANOSECONDS_PER_SECOND;
      }

      // Normalize timespec
      if (deadline.tv_nsec > NANOSECONDS_PER_SECOND) {
        deadline.tv_sec++;
        deadline.tv_nsec -= NANOSECONDS_PER_SECOND;
      }

      timespec now = {};
      if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
        std::cerr << "clock_gettime: " << strerror(errno) << std::endl;
        return 1;
      }

      if (deadline.tv_sec > now.tv_sec ||
          (deadline.tv_sec == now.tv_sec && deadline.tv_nsec > now.tv_nsec)) {
        if (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &deadline,
                            nullptr) == -1) {
          std::cerr << "clock_nanosleep: " << strerror(errno) << std::endl;
          return 1;
        } else {
//                    std::cout << "deadline: " << getTimeString(deadline) << ", now: " << getTimeString(now) \
//                              << ", sleep time: " << (deadline.tv_sec - now.tv_sec) * 1000000 + (deadline.tv_nsec - now.tv_nsec) / 1000 \
//                              << "us" << std::endl;  // NOLINT
        }
      }

      // check if packet is of type IPv4 or IPv6
      pcpp::Packet parsedPacket(&rawPacket);
      if ((!parsedPacket.isPacketOfType(pcpp::IPv4)) && (!parsedPacket.isPacketOfType(pcpp::IPv6))) {
        std::cerr << "the packet is of not type IPv4 or IPv6" << std::endl;
        continue;
      }

      // process the packet in the IP reassembly mechanism
      pcpp::Packet *result = ipReassembly.processPacket(&parsedPacket, status);

      // write fragment/packet to file if:
      // - packet is fully reassembled (status of REASSEMBLED)
      // - packet isn't a fragment or isn't an IP packet and the user asked to write all packets to output
      if ((status != pcpp::IPReassembly::REASSEMBLED) &&
          (status != pcpp::IPReassembly::NON_IP_PACKET) && (status != pcpp::IPReassembly::NON_FRAGMENT)) {
        continue;
      }

      sockaddr_in addr{};
      memset(&addr, 0, sizeof(addr));
      addr.sin_family = AF_INET;
      addr.sin_port = htons(result->getLayerOfType<pcpp::UdpLayer>()->getDstPort());
      addr.sin_addr.s_addr = has_override_ip ? override_ip_addr.s_addr : inet_addr("127.0.0.1");

      // if ((ntohs(addr.sin_port) == 32245) || (ntohs(addr.sin_port) == 32246) || (ntohs(addr.sin_port) == 32247) || (ntohs(addr.sin_port) == 32248)) {
      //     std::cout << ntohs(addr.sin_port) << "   " << addr.sin_port << "   " << ip4Packet->getLayerOfType<pcpp::UdpLayer>()->getDstPort() << std::endl;
      //     continue;
      // }

      auto *payload_layer = result->getLayerOfType<pcpp::PayloadLayer>();
      if (!payload_layer) {
        std::cerr << "payload layer get nullptr, dst addr: "
                  << result->getLayerOfType<pcpp::IPv4Layer>()->getDstIPAddress()
                  << ", src addr: " << result->getLayerOfType<pcpp::IPv4Layer>()->getSrcIPAddress()
                  << ", dst port: " << result->getLayerOfType<pcpp::UdpLayer>()->getDstPort()
                  << ", src port: " << result->getLayerOfType<pcpp::UdpLayer>()->getSrcPort()
                  << ", protocol: " << result->getLayerOfType<pcpp::UdpLayer>()->getProtocol()
                  << ", time stamp: " << getTimeString(rawPacket.getPacketTimeStamp())
                  << std::endl;
        continue;
      }

      auto n = sendto(fd, payload_layer->getData(), payload_layer->getDataLen(), 0, \
                                reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
      if (n != payload_layer->getDataLen()) {
        std::cerr << "sendto: " << strerror(errno) << std::endl;
      } else {
//                 std::cout << "send " << n << " [Bytes], to dst port: " << ntohs(addr.sin_port) << " ,dst ip: " \
//                           << result->getLayerOfType<pcpp::IPv4Layer>()->getDstIPv4Address().toString() \
//                           << " ,time: " << getTimeString(rawPacket.getPacketTimeStamp()) \
//                           << " ,deadline: " << getTimeString(deadline) << std::endl;  // NOLINT
      }

      if (send_to_mdc) {
        sockaddr_in mdc_addr{};
        memset(&mdc_addr, 0, sizeof(mdc_addr));
        mdc_addr.sin_family = AF_INET;
        mdc_addr.sin_port = htons(result->getLayerOfType<pcpp::UdpLayer>()->getDstPort());
        mdc_addr.sin_addr.s_addr = has_override_ip ? override_ip_addr.s_addr : inet_addr("224.0.1.200");
        auto mdc_n = sendto(fd, payload_layer->getData(), payload_layer->getDataLen(), 0, \
                                reinterpret_cast<sockaddr *>(&mdc_addr), sizeof(mdc_addr));
        if (mdc_n != payload_layer->getDataLen()) {
          std::cerr << "sendto: " << strerror(errno) << std::endl;
        }
      }
      if (status == pcpp::IPReassembly::REASSEMBLED) {
        delete result;  // free packet
      }
    }

    std::cout << "read one loop, repeat: " << repeat << " ,loop_cnt: " << loop_cnt++ << std::endl;
    reader->close();
  }
  RestoreTerminal();
}
