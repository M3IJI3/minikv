//
// Created by Jie Mei on 2026-06-28.
//
#pragma once

#include "skiplist.h"
#include "wal.h"
#include "slice.h"

#include <string>

namespace minikv {
    /**
     * DB - 存储引擎主类
     *
     * 职责:
     *   1. 管理 MemTable(跳表): 提供内存索引
     *   2. 管理 WAL: 提供持久化和崩溃恢复
     *   3. 对外提供 Put/Get/Delete 借口
     *
     * 工作流程:
     *   Put: 写 WAL -> 写跳表
     *   Get: 查跳表
     *   Delete: 写 WAL -> 删跳表
     *   启动: 读 WAL -> 重放 -> 重建跳表
     */
    class DB {
    public:
        /**
         * 构造函数
         * @param db_name 数据库名称（用于生成文件名）
         *
         * 工作流程：
         *   1. 构造 WAL 写入器（追加模式）
         *   2. 构造跳表（空）
         *   3. 调用 Recover() 从 WAL 恢复数据
         */
        explicit DB(const std::string& db_name);

        /***
         * 析构函数
         * 确保 WAL 刷盘并关闭文件
         */
        ~DB();

        /**
         * 写入键值对
         *
         * 流程:
         *   1. wal_.Put(key, value) -> write log
         *   2. memtable_Insert(key, value) -> update skiplist
         */
        void Put(const Slice& key, const Slice& value);

        /**
         * 读取键对应的值
         *
         * @param key   要查找的键
         * @param value 输出参数，存储找到的值
         * @return true 表示找到，false 表示不存在
         */
        bool Get(const Slice &key, std::string *value);

        /**
         * 删除键
         *
         * 流程：
         *   1. wal_.Delete(key)   → 写日志
         *   2. memtable_.Delete(key) → 从跳表删除
         */
        void Delete(const Slice& key);

    private:
        std::string db_name_;                           // 数据库名称
        SkipList<std::string, std::string> memtable_;   // 内存跳表 (Memtable)
        WALWriter wal_;                                 // WAL 写入器

        /**
         * 从 WAL 恢复数据
         *
         * 流程:
         *   1. 打开 WAL 文件
         *   2. 逐条读取记录
         *   3. 根据类型 (PUT/DELETE) 重放操作到列表
         *
         * 注意: 在构造函数中自动调用
         */
        void Recover();
    };
}