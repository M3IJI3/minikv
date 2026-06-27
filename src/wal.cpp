//
// Created by Jie Mei on 2026-06-27.
//
#include "minikv/wal.h"
#include <cstring>
#include <chrono>
#include <iostream>
#include <vector>  // ← 加上这个

namespace minikv {

    // ============ CRC32 计算 ============
    static uint32_t CRC32(const char* data, size_t len) {
        uint32_t crc = 0xFFFFFFFF;
        for (size_t i = 0; i < len; i++) {
            crc ^= static_cast<uint8_t>(data[i]);
            for (int j = 0; j < 8; j++) {
                if (crc & 1) {
                    crc = (crc >> 1) ^ 0xEDB88320;
                } else {
                    crc >>= 1;
                }
            }
        }
        return ~crc;
    }

    // ============ WALWriter ============

    WALWriter::WALWriter(const std::string& filename) : filename_(filename) {
        file_.open(filename_, std::ios::binary | std::ios::app);
        if (!file_.is_open()) {
            file_.open(filename_, std::ios::binary | std::ios::out | std::ios::app);
        }
    }

    WALWriter::~WALWriter() {
        if (file_.is_open()) {
            file_.close();
        }
    }

    void WALWriter::Put(const Slice& key, const Slice& value) {
        WriteRecord(RecordType::PUT, key, value);
    }

    void WALWriter::Delete(const Slice& key) {
        WriteRecord(RecordType::DELETE, key, Slice());
    }

    void WALWriter::Sync() {
        if (file_.is_open()) {
            file_.flush();
        }
    }

    void WALWriter::WriteRecord(RecordType type, const Slice& key, const Slice& value) {
        uint32_t key_len = key.size();
        uint32_t value_len = value.size();

        // 总大小: type(1) + key_len(4) + value_len(4) + key + value
        size_t total_size = 1 + 4 + 4 + key_len + value_len;

        std::vector<char> buffer(total_size);
        size_t offset = 0;

        // 1. 写入 type (1 byte)
        buffer[offset++] = static_cast<char>(type);

        // 2. 写入 key_len (4 bytes)
        memcpy(&buffer[offset], &key_len, 4);
        offset += 4;  // ← 关键！offset 前进 4 字节

        // 3. 写入 value_len (4 bytes)
        memcpy(&buffer[offset], &value_len, 4);
        offset += 4;  // ← 关键！offset 前进 4 字节

        // 4. 写入 key
        memcpy(&buffer[offset], key.data(), key_len);
        offset += key_len;  // ← 关键！

        // 5. 写入 value
        memcpy(&buffer[offset], value.data(), value_len);
        offset += value_len;  // ← 关键！

        // 计算 CRC
        uint32_t crc = CRC32(buffer.data(), total_size);

        // 写入文件：先 CRC，再数据
        file_.write(reinterpret_cast<const char*>(&crc), 4);
        file_.write(buffer.data(), total_size);

        // 刷盘
        file_.flush();

        // 调试信息
        std::cout << "[WAL Write] type=" << (int)type
                  << " key_len=" << key_len
                  << " value_len=" << value_len
                  << " crc=" << crc
                  << " total_size=" << total_size << std::endl;
    }

    // ============ WALReader ============

    WALReader::WALReader(const std::string& filename) : filename_(filename) {
        file_.open(filename_, std::ios::binary | std::ios::in);
    }

    bool WALReader::ReadAll(std::function<void(RecordType, Slice, Slice)> callback) {
        if (!file_.is_open()) {
            return false;
        }

        file_.seekg(0, std::ios::beg);

        int count = 0;
        while (true) {
            RecordType type;
            std::string key, value;

            if (!ReadRecord(&type, &key, &value)) {
                break;
            }

            callback(type, Slice(key), Slice(value));
            count++;
        }

        return count > 0;
    }

    bool WALReader::ReadRecord(RecordType* type, std::string* key, std::string* value) {
        // 读取 CRC
        uint32_t stored_crc;
        file_.read(reinterpret_cast<char*>(&stored_crc), 4);
        if (file_.eof()) {
            return false;
        }
        if (file_.fail()) {
            return false;
        }

        // 读取 type
        char type_byte;
        file_.read(&type_byte, 1);
        if (file_.fail()) {
            return false;
        }
        *type = static_cast<RecordType>(type_byte);

        // 读取 key_len
        uint32_t key_len;
        file_.read(reinterpret_cast<char*>(&key_len), 4);
        if (file_.fail()) {
            return false;
        }

        // 读取 value_len
        uint32_t value_len;
        file_.read(reinterpret_cast<char*>(&value_len), 4);
        if (file_.fail()) {
            return false;
        }

        // 读取 key
        key->resize(key_len);
        file_.read(&(*key)[0], key_len);
        if (file_.fail()) {
            return false;
        }

        // 读取 value
        value->resize(value_len);
        file_.read(&(*value)[0], value_len);
        if (file_.fail()) {
            return false;
        }

        // 验证 CRC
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

        if (calc_crc != stored_crc) {
            std::cout << "[WAL Read] CRC mismatch! stored=" << stored_crc
                      << " calc=" << calc_crc << std::endl;
            return false;
        }

        return true;
    }

} // namespace minikv