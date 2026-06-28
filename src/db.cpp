//
// Created by Jie Mei on 2026-06-28.
//
#include "minikv/db.h"

#include <iostream>

namespace minikv {
    /**
     * DB 构造函数
     *
     * 参数：db_name - 数据库名称，用于生成 WAL 文件名
     *
     * 工作流程：
     *   1. 用 db_name 构造 WAL 写入器（自动打开/创建日志文件）
     *   2. 跳表 memtable_ 使用默认构造（空的）
     *   3. 调用 Recover() 从 WAL 恢复数据
     *
     * 注意：
     *   - 初始化列表的顺序 = 成员变量声明的顺序
     *   - wal_(db_name + ".wal") 生成 "mydb.wal" 这样的文件名
     */
    DB::DB(const std::string& db_name_) :
        db_name_(db_name_),             // 保存数据库名
        wal_(db_name_ + ".wal"),   // 构造 WAL 写入器, 文件名为 xxx.wal
        memtable_() {                      // 跳表默认构造 (空表)

        // 启动时自动恢复数据
        Recover();
    }

    /**
     * DB 析构函数
     *
     * 工作流程：
     *  1. WALWriter 析构时会自动刷盘并关闭文件
     *  2. SkipList 析构时会释放所有节点
     *
     * 注意：
     *   - 利用 RAII，不需要手动释放资源
     *   - 析构顺序：成员变量按声明相反的顺序析构
     */
    DB::~DB() {
        // 所有资源由 RAII 自动管理
        // wal_ 析构 → 刷盘 + 关文件
        // memtable_ 析构 → 释放所有节点
    }

    /**
     * 从 WAL 恢复数据
     *
     * 工作流程
     *   1. 创建 WALReader, 打开日志文件
     *   2. 调用 ReadAll() 逐条读取记录
     *   3. 对每条记录
     *      - 如果是 PUT: 插入到跳表
     *      - 如果是 DELETE: 从跳表删除
     *
     * 注意:
     *   - 这个函数在构造函数中自动调用
     *   - 如果日志文件不存在, 说明是第一次启动, 跳过恢复
     *   - 恢复完成后, 内存跳表就和崩溃前一致了
     */
    void DB::Recover() {
        WALReader reader(db_name_ + ".wal");

        reader.ReadAll([this](RecordType type, Slice key, Slice value) {
            if (type == RecordType::PUT) {
                memtable_.Insert(key.ToString(), value.ToString());
            } else if (type == RecordType::DELETE) {
                memtable_.Delete(key.ToString());
            }
        });
    }

    /**
     * 写入键值对
     *
     * 流程 (必须先写 WAL, 再写跳表)
     * 1. wal_.Put(key, value)         -> 先写日志 (持久化)
     * 2. memtable_.Insert(key, value) -> 再写跳表 (内存)
     *
     * 为什么先写 WAL?
     *    - 如果写完 WAL 后断电, 重启后能从 WAL 恢复
     *    - 如果先写跳表再写 WAL, 跳表写完了但 WAL 没写完, 断电后数据丢失
     *    - WAL 是 “预写” 日志, 所以必须先写
     */
    void DB::Put(const Slice &key, const Slice &value) {
        // 写 WAL (磁盘)
        wal_.Put(key, value);
        // 写跳表
        memtable_.Insert(key.ToString(), value.ToString());
    }

    /**
     * 删除键
     *
     * 流程 (同样先写 WAL, 再删跳表)
     *   1. wal_.Delete(key)        -> 先写日志 (持久化)
     *   2. memtable_Delete(key)    -> 再从跳表删除
     *
     * 注意:
     *   - Delete 在 WAL 中是一条独立的记录, 不是 Put 空值
     *   - 这样恢复时分区分 “值为空” 和 “被删除”
     */
    void DB::Delete(const Slice &key) {
        // 写 WAL (磁盘)
        wal_.Delete(key);
        // 删跳表 (内存)
        memtable_.Delete(key.ToString());
    }

    /**
     * 读取键对应的值
     *
     * 流程:
     *   1. 直接从跳表找 Key
     *   2. 如果找到, 把 Value 复制到输出参数, 返回true
     *   3. 如果没找到, 返回 false
     *
     * 注意:
     *   - Get 只读内存 (跳表), 不涉及磁盘 I/O
     *   - 所以速度快
     *   - 目前数据全部在内存中, 没有 SSTable 磁盘存储
     */
    bool DB::Get(const Slice &key, std::string *value) {
        std::string found_value;
        bool ok = memtable_.Get(key.ToString(), &found_value);
        if (ok) {
            *value = found_value;
        }
        return ok;
    }


}
