/**
* ============================================================================
 * WAL (Write-Ahead Log) 预写日志
 * ============================================================================
 *
 * 【核心价值】
 * 1. 性能：将随机写转为顺序写，大幅提升写入速度
 * 2. 持久性：数据先落盘，崩溃后可通过日志恢复
 *
 * 【工作流程】
 *   写入请求 → 追加到 WAL（顺序写，快）→ 写入内存跳表 → 返回成功
 *   恢复流程 → 读取 WAL → 重放所有操作 → 重建内存数据
 *
 * 【为什么快】
 *   - WAL：顺序追加写入，无需磁盘寻道
 *   - 数据文件：随机写入，需要频繁寻道
 *   - 顺序写比随机写快 100 倍以上
 *
 * 【断电保护】
 *   - 数据在 WAL 缓存（未 fsync）：可能丢失
 *   - 数据在磁盘（已 fsync）：安全
 *   - 写入不完整：CRC 校验检测到，丢弃
 *
 * 【日志格式】
 *   ┌──────────┬──────────┬───────────┬──────────────┐
 *   │ CRC32    │ KeyLen   │ ValueLen  │ Key + Value  │
 *   │ (4 bytes)│ (4 bytes)│ (4 bytes) │ (changeable) │
 *   └──────────┴──────────┴───────────┴──────────────┘
 *
 * 【数据恢复】
 *   1. 打开 WAL 文件
 *   2. 逐条读取记录
 *   3. 校验 CRC，跳过损坏记录
 *   4. 根据记录类型（PUT/DELETE）重放操作
 *   5. 重建内存跳表
 *
 * ============================================================================
 */

#pragma once

#include "slice.h"
#include <string>
#include <fstream>
#include <functional>
#include <vector>

namespace minikv {
    // WAL 记录类型
    enum class RecordType : uint8_t {
        PUT = 1,        // write
        DELETE = 2,     // delete
    };

    // WAL 写入器
    class WALWriter {
    public:
        // explict: 必须显示构造
        explicit WALWriter(const std::string& filename);
        ~WALWriter();

        // 追加一条 PUT 记录
        void Put(const Slice& key, const Slice& value);

        // 追加一条 DELETE 记录
        void Delete(const Slice& key);

        // 强制刷盘
        void Sync();

    private:
        std::fstream file_;
        std::string filename_;

        // 计算 CRC32
        // uint32_t CalcCRC(const char* data, size_t len);

        // 写入一条记录 (内部使用)
        void WriteRecord(RecordType type, const Slice& key, const Slice& value);
    };

    // WAL 读取器 (用户恢复)
    class WALReader {
    public:
        explicit WALReader(const std::string& filename);

        // 读取所有记录, 回调处理
        // 返回值: 成功读取的记录数
        bool ReadAll(std::function<void(RecordType, Slice, Slice)> callback);

        // 获取最后一条记录的偏移量 (用于截断)
        size_t GetLastOffset() const;

    private:
        std::fstream file_;
        std::string filename_;

        bool ReadRecord(RecordType* type, std::string* key, std::string* value);
    };
}