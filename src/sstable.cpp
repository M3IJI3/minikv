//
// Created by Jie Mei on 2026-06-30.
//
#include "minikv/sstable.h"
#include <fstream>
#include <cstring>
#include <iostream>

/**
 *  文件最终格式
 * ┌──────────────────────┐
 * │ Data Block 1         │  ← offset = 0
 * ├──────────────────────┤
 * │ Data Block 2         │  ← offset = 4096
 * ├──────────────────────┤
 * │ Data Block 3         │  ← offset = 8192
 * ├──────────────────────┤
 * │ Index Block          │  ← index_offset = 12288
 * │  key3 → 0            │
 * │  key6 → 4096         │
 * │  key9 → 8192         │
 * ├──────────────────────┤
 * │ Footer               │
 * │  index_offset = 12288│
 * │  num_blocks = 3      │
 * └──────────────────────┘
 *
 */
namespace minikv {
    // ============================================================
    // 构造函数
    // ============================================================
    // 作用：初始化 SSTable 构建器
    // 参数：block_size - 每个数据块的大小（默认 4KB）
    //
    // 工作流程：
    //   1. 保存块大小
    //   2. 初始化计数为 0
    //   3. 清空当前块（准备接收数据）
    //   4. 清空已完成块列表
    // ============================================================
    SSTableBuilder::SSTableBuilder(size_t block_size) : block_size_(block_size), count_(0) {
        // 清空当前块
        current_block_.data.clear();
        current_block_.last_key.clear();
        current_block_.offset = 0;

        // 已完成块列表为空
        blocks_.clear();
    }

    // ============================================================
    // FinishBlock - 封块
    // ============================================================
    // 作用：把当前块移到"已完成列表"，准备新块
    //
    // 工作流程：
    //   1. 如果当前块是空的，直接返回
    //   2. 把当前块保存到 blocks_（已完成列表）
    //   3. 重置 current_block_（准备接收新数据）
    // ============================================================
    void SSTableBuilder::FinishBlock() {
        // 空块不封
        if (current_block_.data.empty()) {
            return;
        }

        // 把当前块移到已完成列表
        blocks_.push_back(current_block_);

        // 重置当前块
        current_block_.data.clear();
        current_block_.last_key.clear();
        current_block_.offset = 0;
    }

    // ============================================================
    // Add - 添加一条 key-value 记录
    // ============================================================
    // 作用：把一条数据写入当前数据块
    // 参数：key - 键，value - 值
    //
    // 工作流程：
    //   1. 估算这条记录会占多少空间
    //   2. 如果当前块快满了，先封块
    //   3. 把数据写入当前块
    //   4. 更新 last_key 和计数
    // ============================================================
    void SSTableBuilder::Add(const Slice &key, const Slice &value) {
        // 计算这条记录的大小:
        // key_len(4) + key + value_len(4) + value
        size_t record_size = 4 + key.size() + 4 + value.size();

        // 如果当前块 + 新纪录 > 块大小, 先封块
        if (current_block_.data.size() + record_size > block_size_) {
            FinishBlock();
        }

        // ---- 写入数据到当前块 ----
        uint32_t key_len = static_cast<uint32_t>(key.size());
        uint32_t value_len = static_cast<uint32_t>(value.size());

        // 写入 key_len (4 字节)
        current_block_.data.append(reinterpret_cast<const char*>(&key_len), sizeof(key_len));

        // 写入 key 数据
        current_block_.data.append(key.data(), key_len);

        // 写入 value_len (4 字节)
        current_block_.data.append(reinterpret_cast<const char*>(&value_len), sizeof(value_len));

        // 写入 value 数据
        current_block_.data.append(value.data(), value_len);

        // 更新当前块到最后一个 key
        current_block_.last_key = key.ToString();

        // 计数加 1
        count_++;
    }

    // ============================================================
    // Finish - 完成构建，写入磁盘文件
    // ============================================================
    // 作用：把所有数据块 + 索引块 + Footer 写入 SSTable 文件
    // 参数：filename - 输出的 SSTable 文件名
    //
    // 工作流程：
    //   1. 如果当前块还有数据，先封块
    //   2. 打开文件
    //   3. 写入所有 Data Block
    //   4. 记录每个 Data Block 的位置（offset）
    //   5. 写入 Index Block
    //   6. 写入 Footer
    //   7. 关闭文件
    // ============================================================
    void SSTableBuilder::Finish(const std::string& filename) {
        // 1. 如果当前块还有数据, 先封块
        if (!current_block_.data.empty()) {
            FinishBlock();
        }

        // 如果没有任何数据, 不创建文件
        if (blocks_.empty()) { return; }

        // 2. 打开文件
        std::ofstream file(filename, std::ios::binary);
        if (!file.is_open()) { return; }

        // 3. 写入所有 Data Block, 记录每个块的位置
        for (size_t i = 0 ; i < blocks_.size(); i++) {
            // 记录当前块在文件中的起始位置
            blocks_[i].offset = file.tellp();

            // 写入数据块内容
            file.write(blocks_[i].data.data(), blocks_[i].data.size());
        }

        // 4. 记录 Index Block 的起始位置
        size_t index_offset = file.tellp();

        // 5. 写入 Index Block
        // 格式: N (块数量) + 每个块: [last_key_len(4)][last_key][offset(8)]
        uint32_t num_blocks = static_cast<uint32_t>(blocks_.size());
        file.write(reinterpret_cast<const char*>(&num_blocks), 4);

        for (size_t i = 0 ; i < blocks_.size(); i++) {
            uint32_t key_len = static_cast<uint32_t>(blocks_[i].last_key.size());
            uint64_t offset = static_cast<uint64_t>(blocks_[i].offset);

            file.write(reinterpret_cast<const char*>(&key_len), 4);
            file.write(blocks_[i].last_key.data(), key_len);
            file.write(reinterpret_cast<const char*>(&offset), 8);
        }

        // 6. 写入 Footer
        // 格式: [index_offset(8)][num_blocks(4)]
        file.write(reinterpret_cast<const char*>(&index_offset), 8);
        file.write(reinterpret_cast<const char*>(&num_blocks), 4);

        // 7. 关闭文件
        file.close();
    }

    // ============================================================
    // SSTableReader::Open - 打开并解析 SSTable 文件
    // ============================================================
    // 作用：打开文件，读取 Footer 和 Index，构建内存索引
    // 参数：filename - SSTable 文件路径
    // 返回：true 表示成功，false 表示失败
    //
    // 工作流程：
    //   1. 打开文件（二进制模式）
    //   2. 读取 Footer（文件末尾 12 字节）
    //   3. 从 Footer 获取 Index Block 位置
    //   4. 读取 Index Block，构建内存索引
    //   5. 保存文件句柄供后续查询使用
    // ============================================================
    bool SSTableReader::Open(const std::string &filename) {
        // 1. 打开文件
        file_.open(filename, std::ios::binary);
        if (!file_.is_open()) {
            return false;
        }

        // 2. 读取 Footer
        if (!ReadFooter()) {
            file_.close();
            return false;
        }

        // 3. 读取 Index
        if (!ReadIndex()) {
            file_.close();
            return false;
        }

        return true;
    }

    // ============================================================
    // SSTableReader::ReadFooter - 读取文件尾部 Footer
    // ============================================================
    // 作用：从文件末尾读取 Footer，获取 Index Block 位置
    // 返回：true 表示成功，false 表示失败
    //
    // Footer 格式：
    //   [index_offset: 8 字节][num_blocks: 4 字节]
    //   共 12 字节，固定在文件末尾
    // ============================================================
    bool SSTableReader::ReadFooter() {
        // 移动到文件末尾，往前 12 字节
        file_.seekg(-12, std::ios::end);
        if (file_.fail()) {
            return false;
        }

        // 读取 index_offset（8 字节）
        file_.read(reinterpret_cast<char*>(&index_offset_), 8);
        if (file_.fail()) {
            return false;
        }

        // 读取 num_blocks（4 字节）
        uint32_t num_blocks;
        file_.read(reinterpret_cast<char*>(&num_blocks), 4);
        if (file_.fail()) {
            return false;
        }

        // 注意：num_blocks 就是索引条目的数量
        // 但 num_entries_ 是数据条数，暂时无法从文件获取
        // 可以存到成员变量，或者忽略

        return true;
    }

    // ============================================================
    // SSTableReader::ReadIndex - 读取 Index Block
    // ============================================================
    // 作用：从文件读取 Index Block，构建内存索引
    // 返回：true 表示成功，false 表示失败
    //
    // Index Block 格式：
    //   [num_entries: 4 字节]
    //   [key_len: 4 字节][key: 变长][offset: 8 字节]
    //   [key_len: 4 字节][key: 变长][offset: 8 字节]
    //   ...
    // ============================================================
    bool SSTableReader::ReadIndex() {
        // 移动到 Index Block 位置
        file_.seekg(index_offset_, std::ios::beg);
        if (file_.fail()) {
            return false;
        }

        // 读取索引条目数量
        uint32_t num_entries;
        file_.read(reinterpret_cast<char*>(&num_entries), 4);
        if (file_.fail()) {
            return false;
        }

        // 清空并预留空间
        index_.clear();
        index_.reserve(num_entries);

        // 逐条读取索引
        for (uint32_t i = 0; i < num_entries; i++) {
            uint32_t key_len;
            uint64_t offset;

            // 读取 key 长度
            file_.read(reinterpret_cast<char*>(&key_len), 4);
            if (file_.fail()) break;

            // 读取 key 数据
            std::string last_key(key_len, '\0');
            file_.read(&last_key[0], key_len);
            if (file_.fail()) break;

            // 读取块偏移量
            file_.read(reinterpret_cast<char*>(&offset), 8);
            if (file_.fail()) break;

            // 存入索引
            index_.push_back({last_key, offset});
        }

        // 保存总数据条数（从 Builder 无法获取，先设为 0）
        num_entries_ = 0;

        return !index_.empty();
    }

    // ============================================================
    // SSTableReader::GetFromBlock - 在数据块中查找 key
    // ============================================================
    // 作用：读取一个 Data Block，在块内查找指定的 key
    // 参数：offset - 数据块在文件中的起始位置
    //      key - 要查找的键
    //      value - 输出参数，找到的值
    // 返回：true 表示找到，false 表示未找到
    //
    // 数据块格式：
    //   [key_len: 4 字节][key: 变长][value_len: 4 字节][value: 变长]
    //   [key_len: 4 字节][key: 变长][value_len: 4 字节][value: 变长]
    //   ...
    // ============================================================
    bool SSTableReader::GetFromBlock(uint64_t offset, const Slice &key, std::string *value) {
        file_.seekg(offset, std::ios::beg);
        if (file_.fail()) {
            return false;
        }

        while (true) {
            // 检查是否到文件末尾
            if (file_.eof()) {
                break;
            }

            // 记录当前位置，如果读取失败可以恢复
            std::streampos pos = file_.tellg();

            // 读取 key_len
            uint32_t key_len;
            file_.read(reinterpret_cast<char*>(&key_len), 4);
            if (file_.fail()) {
                break;
            }

            // 读取 key
            std::string current_key;
            current_key.resize(key_len);
            file_.read(&current_key[0], key_len);
            if (file_.fail()) {
                break;
            }

            // 读取 value_len
            uint32_t value_len;
            file_.read(reinterpret_cast<char*>(&value_len), 4);
            if (file_.fail()) {
                break;
            }

            // 读取 value
            std::string current_value;
            current_value.resize(value_len);
            file_.read(&current_value[0], value_len);
            if (file_.fail()) {
                break;
            }

            // 比较
            if (key == Slice(current_key)) {
                *value = current_value;
                return true;
            }

            // 如果当前 key 已经大于目标 key，提前退出
            if (Slice(current_key) > key) {
                break;
            }
        }

        return false;
    }

    // ============================================================
    // SSTableReader::Get - 查询 key
    // ============================================================
    // 作用：在 SSTable 文件中查找 key
    // 参数：key - 要查找的键
    //      value - 输出参数，找到的值
    // 返回：true 表示找到，false 表示未找到
    //
    // 工作流程：
    //   1. 如果索引为空，返回 false
    //   2. 二分查找索引，定位到数据块
    //   3. 调用 GetFromBlock 在数据块中查找
    // ============================================================
    bool SSTableReader::Get(const Slice& key, std::string* value) {
        if (index_.empty()) {
            return false;
        }

        size_t left = 0;
        size_t right = index_.size();


        while (left < right) {
            size_t mid = left + (right - left) / 2;

            if (index_[mid].last_key < key.ToString()) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }

        size_t block_idx = left;
        if (block_idx >= index_.size()) {
            block_idx = index_.size() - 1;
        }

        uint64_t block_offset = index_[block_idx].offset;

        return GetFromBlock(block_offset, key, value);
    }

    // ============================================================
    // SSTableReader::Close - 关闭文件
    // ============================================================
    // 作用：关闭打开的文件，释放资源
    //
    // 工作流程：
    //   1. 检查文件是否打开
    //   2. 如果打开则关闭
    //   3. 清空索引
    // ============================================================
    void SSTableReader::Close() {
        if (file_.is_open()) {
            file_.close();
        }
        // 清空索引，释放内存
        index_.clear();
        num_entries_ = 0;
        index_offset_ = 0;
    }
}













