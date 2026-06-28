# MiniKV

[![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![CMake](https://img.shields.io/badge/CMake-3.10+-brightgreen.svg)](https://cmake.org/)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

一个基于跳表（Skip List）和预写日志（WAL）的轻量级键值存储引擎，C++17 实现。

---

## 已实现功能

### Slice（字符串视图）
- 轻量级字符串引用，零拷贝
- 支持从 `const char*`、`std::string`、指针+长度构造
- 类比 `std::string_view`

### SkipList（跳表）
- 基于跳表的有序内存索引
- 支持 `Insert` / `Search` / `Delete`，平均 O(log n)
- 节点使用 `malloc` + placement new 一次性分配
- 随机层高生成（25% 晋升概率，最大 16 层）
- 指针使用 `std::atomic`，为并发访问做准备

### WAL（预写日志）
- `WALWriter`：追加写入，支持 `Put` / `Delete`
- `WALReader`：读取并回调重放，支持崩溃恢复
- 日志格式：`CRC32 (4) + Type (1) + KeyLen (4) + ValueLen (4) + Key + Value`
- 每条记录独立 CRC32 校验，损坏记录自动丢弃

---

## 快速开始

```bash
mkdir build && cd build
cmake ..
make
