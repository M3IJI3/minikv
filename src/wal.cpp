//
// Created by Jie Mei on 2026-06-27.
//
#include "minikv/wal.h"
#include <cstring>
#include <chrono>
#include <iostream>
#include <vector>

namespace minikv {

    // ============================================================
    // CRC32 计算函数（私有工具函数）
    // ============================================================
    // 作用：对任意长度的数据计算 32 位 CRC 校验值
    // 原理：把数据看作二进制数，用固定多项式做"除法"，余数就是校验值
    // 用途：写入时计算并存储，读取时重新计算并比对，检测数据是否损坏
    // 参数：data - 要校验的数据指针，len - 数据长度
    // 返回：32 位 CRC 校验值（0 ~ 0xFFFFFFFF）
    // 注意：这是标准 CRC-32（zlib/以太网），与硬件指令和查表法兼容
    // ============================================================
    static uint32_t CRC32(const char* data, size_t len) {
        uint32_t crc = 0xFFFFFFFF;              // 初始值全为 1，增加对开头 0 的敏感度
        for (size_t i = 0; i < len; i++) {
            crc ^= static_cast<uint8_t>(data[i]); // 当前字节与 CRC 低 8 位异或，混合进去
            for (int j = 0; j < 8; j++) {         // 处理 8 个 bit
                if (crc & 1) {                    // 如果最低位是 1
                    crc = (crc >> 1) ^ 0xEDB88320; // 右移一位，再与多项式异或
                } else {                          // 如果最低位是 0
                    crc >>= 1;                    // 只右移一位
                }
            }
        }
        return ~crc;  // 取反后返回，这是标准 CRC-32 的要求
    }

    // ============================================================
    // WALWriter（预写日志写入器）
    // ============================================================
    // 作用：将写操作（PUT / DELETE）以追加方式写入日志文件
    // 格式：CRC(4) + Type(1) + KeyLen(4) + ValueLen(4) + Key + Value
    // 用途：崩溃恢复时重放日志，保证数据不丢失（WAL 是数据库的"后悔药"）
    // 线程安全：目前不是线程安全的，需要外部加锁
    // ============================================================

    // ---------- 构造函数 ----------
    // 作用：打开（或创建）日志文件，以二进制追加模式打开
    // 参数：filename - 日志文件路径
    // 注意：std::ios::app 保证每次写入都在文件末尾，不会覆盖已有数据
    WALWriter::WALWriter(const std::string& filename) : filename_(filename) {
        file_.open(filename_, std::ios::binary | std::ios::app);
        if (!file_.is_open()) {
            // 如果文件不存在，创建它（std::ios::out 会创建新文件）
            file_.open(filename_, std::ios::binary | std::ios::out | std::ios::app);
        }
    }

    // ---------- 析构函数 ----------
    // 作用：关闭文件，释放资源
    // 注意：如果程序崩溃，析构函数不会执行，但操作系统会回收文件句柄
    //       此时未刷盘的数据可能丢失（由 fsync/flush 保证写入时机）
    WALWriter::~WALWriter() {
        if (file_.is_open()) {
            file_.close();
        }
    }

    // ---------- Put ----------
    // 作用：写入一条 PUT 操作（插入或更新键值对）
    // 参数：key - 键，value - 值
    // 流程：封装成 Record，调用 WriteRecord 写入
    // 用途：用户调用 db.Put() 时，先写 WAL，再写 MemTable
    void WALWriter::Put(const Slice& key, const Slice& value) {
        WriteRecord(RecordType::PUT, key, value);
    }

    // ---------- Delete ----------
    // 作用：写入一条 DELETE 操作（删除键）
    // 参数：key - 要删除的键
    // 流程：封装成 DELETE 记录，value 为空（len=0），调用 WriteRecord 写入
    // 用途：用户调用 db.Delete() 时，先写 WAL（记录删除操作），再写 MemTable
    void WALWriter::Delete(const Slice& key) {
        WriteRecord(RecordType::DELETE, key, Slice());  // value 传空 Slice
    }

    // ---------- Sync ----------
    // 作用：强制将缓冲区数据刷到磁盘
    // 原理：调用 std::ofstream::flush()，将 C++ 流缓冲区数据写入 OS 内核缓冲区
    // 注意：flush() 不保证数据落盘，要想真正落盘需要 fsync（平台相关）
    // 用途：用户可以主动调用 Sync() 来确保日志已写入磁盘
    void WALWriter::Sync() {
        if (file_.is_open()) {
            file_.flush();
        }
    }

    // ---------- WriteRecord（核心私有函数） ----------
    // 作用：将一条记录序列化成二进制格式，计算 CRC，写入文件
    // 格式：CRC(4) + Type(1) + KeyLen(4) + ValueLen(4) + Key(变长) + Value(变长)
    // 参数：type - 操作类型（PUT/DELETE），key - 键，value - 值
    // 流程：
    //   1. 计算 key_len 和 value_len
    //   2. 分配 buffer，按格式填充数据
    //   3. 计算 buffer 的 CRC32
    //   4. 先写 CRC（4 字节），再写 buffer（整条记录）
    //   5. flush 刷盘
    // 注意：CRC 写在最前面，读取时可以快速校验，避免读取损坏的 KeyLen
    void WALWriter::WriteRecord(RecordType type, const Slice& key, const Slice& value) {
        uint32_t key_len = static_cast<uint32_t>(key.size());
        uint32_t value_len = static_cast<uint32_t>(value.size());

        // 计算总大小：Type(1) + KeyLen(4) + ValueLen(4) + Key + Value
        size_t total_size = 1 + 4 + 4 + key_len + value_len;

        // 在栈上分配 buffer（总大小通常很小，几 KB，安全）
        std::vector<char> buffer(total_size);
        size_t offset = 0;

        // 1. 写入操作类型（1 字节）
        buffer[offset++] = static_cast<char>(type);

        // 2. 写入 KeyLen（4 字节，小端序，与平台相关）
        memcpy(&buffer[offset], &key_len, 4);
        offset += 4;

        // 3. 写入 ValueLen（4 字节）
        memcpy(&buffer[offset], &value_len, 4);
        offset += 4;

        // 4. 写入 Key 数据
        memcpy(&buffer[offset], key.data(), key_len);
        offset += key_len;

        // 5. 写入 Value 数据
        memcpy(&buffer[offset], value.data(), value_len);
        offset += value_len;

        // 计算整条记录的 CRC（不含头部 CRC 本身）
        uint32_t crc = CRC32(buffer.data(), total_size);

        // 写入文件：先写 CRC，再写数据
        // 这样读取时先读 CRC，再读数据，可以快速校验
        file_.write(reinterpret_cast<const char*>(&crc), 4);
        file_.write(buffer.data(), total_size);

        // 刷盘：将 C++ 流缓冲区写入 OS 内核
        // 注意：要真正落盘，还需要 fsync（操作系统 API）
        file_.flush();
    }

    // ============================================================
    // WALReader（预写日志读取器）
    // ============================================================
    // 作用：从日志文件中读取所有记录，并回调给调用者
    // 用途：数据库启动时重放 WAL，恢复崩溃前的数据
    // 设计：使用回调函数，让调用者决定如何处理每条记录（解耦）
    // ============================================================

    // ---------- 构造函数 ----------
    // 作用：打开日志文件（只读，二进制模式）
    // 参数：filename - 日志文件路径
    WALReader::WALReader(const std::string& filename) : filename_(filename) {
        file_.open(filename_, std::ios::binary | std::ios::in);
    }

    // ---------- ReadAll ----------
    // 作用：读取文件中的所有记录，对每条记录调用回调函数
    // 参数：callback - 回调函数，签名：void(RecordType, Slice, Slice)
    // 返回：true - 至少读到了 1 条有效记录，false - 文件为空或读取失败
    // 流程：
    //   1. 检查文件是否打开
    //   2. 循环调用 ReadRecord 读取每条记录
    //   3. 对每条记录，将 key 和 value 包装成 Slice，调用 callback
    //   4. 返回是否读到了有效记录
    // 注意：如果某条记录 CRC 校验失败，ReadRecord 返回 false，循环终止
    bool WALReader::ReadAll(std::function<void(RecordType, Slice, Slice)> callback) {
        if (!file_.is_open()) {
            return false;
        }

        file_.seekg(0, std::ios::beg);  // 回到文件开头

        int count = 0;
        while (true) {
            RecordType type;
            std::string key, value;

            // 读取下一条记录
            if (!ReadRecord(&type, &key, &value)) {
                break;  // 读到文件末尾或数据损坏，停止
            }

            // 调用回调，传递记录信息（用 Slice 包装，避免拷贝）
            callback(type, Slice(key), Slice(value));
            count++;
        }

        return count > 0;  // 至少读到一条有效记录，返回 true
    }

    // ---------- ReadRecord（核心私有函数） ----------
    // 作用：从文件中读取单条记录，并校验 CRC
    // 返回：true - 成功读取且 CRC 校验通过，false - 读失败或 CRC 不匹配
    // 流程：
    //   1. 读取 4 字节 CRC，如果读到 EOF，返回 false
    //   2. 读取 Type（1 字节）
    //   3. 读取 KeyLen（4 字节）
    //   4. 读取 ValueLen（4 字节）
    //   5. 根据长度读取 Key 和 Value
    //   6. 重新计算 CRC，与存储的 CRC 比对
    //   7. 不一致则返回 false，一致则返回 true
    // 注意：CRC 不一致说明文件损坏，应停止读取，避免读到错误数据
    bool WALReader::ReadRecord(RecordType* type, std::string* key, std::string* value) {
        // ---------- 1. 读取存储的 CRC ----------
        uint32_t stored_crc;
        file_.read(reinterpret_cast<char*>(&stored_crc), 4);
        if (file_.eof()) {
            return false;  // 正常到达文件末尾
        }
        if (file_.fail()) {
            return false;  // 读取失败（文件损坏）
        }

        // ---------- 2. 读取 Type ----------
        char type_byte;
        file_.read(&type_byte, 1);
        if (file_.fail()) {
            return false;
        }
        *type = static_cast<RecordType>(type_byte);

        // ---------- 3. 读取 KeyLen ----------
        uint32_t key_len;
        file_.read(reinterpret_cast<char*>(&key_len), 4);
        if (file_.fail()) {
            return false;
        }

        // ---------- 4. 读取 ValueLen ----------
        uint32_t value_len;
        file_.read(reinterpret_cast<char*>(&value_len), 4);
        if (file_.fail()) {
            return false;
        }

        // ---------- 5. 读取 Key ----------
        key->resize(key_len);
        file_.read(&(*key)[0], key_len);
        if (file_.fail()) {
            return false;
        }

        // ---------- 6. 读取 Value ----------
        value->resize(value_len);
        file_.read(&(*value)[0], value_len);
        if (file_.fail()) {
            return false;
        }

        // ---------- 7. 校验 CRC ----------
        // 重新组装数据，计算 CRC
        size_t data_size = 1 + 4 + 4 + key_len + value_len;
        std::vector<char> buffer(data_size);
        size_t offset = 0;

        buffer[offset++] = type_byte;

        memcpy(&buffer[offset], &key_len, 4);
        offset += 4;

        memcpy(&buffer[offset], &value_len, 4);
        offset += 4;

        memcpy(&buffer[offset], key->data(), key_len);
        offset += key_len;

        memcpy(&buffer[offset], value->data(), value_len);

        uint32_t calc_crc = CRC32(buffer.data(), data_size);

        // 比对：不一致说明文件在写入后发生了损坏
        if (calc_crc != stored_crc) {
            return false;  // CRC 校验失败
        }

        return true;  // 记录有效
    }

} // namespace minikv