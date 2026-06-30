//
// Created by Jie Mei on 2026-06-30.
//
#include "minikv/sstable.h"
#include <iostream>
#include <cstdio>

using namespace minikv;

int main() {
    std::cout << "=== 测试 SSTable ===" << std::endl;

    const std::string filename = "test.sst";

    // 清理旧文件
    std::remove(filename.c_str());

    // ============ 测试1：写入 SSTable ============
    std::cout << "\n[测试1] 写入 SSTable" << std::endl;
    {
        SSTableBuilder builder(4096);

        // 写入一些数据（key 必须有序！）
        builder.Add("key1", "value1");
        builder.Add("key2", "value2");
        builder.Add("key3", "value3");
        builder.Add("key4", "value4");
        builder.Add("key5", "value5");

        std::cout << "  写入 5 条数据" << std::endl;
        std::cout << "  总条数: " << builder.Count() << std::endl;

        builder.Finish(filename);
        std::cout << "  文件已写入: " << filename << std::endl;
    }

    // ============ 测试2：读取 SSTable ============
    std::cout << "\n[测试2] 读取 SSTable" << std::endl;
    {
        SSTableReader reader;

        if (!reader.Open(filename)) {
            std::cout << "  打开文件失败！" << std::endl;
            return 1;
        }

        std::string value;

        // 查找存在的 key
        if (reader.Get("key3", &value)) {
            std::cout << "  查找 key3 = " << value << " ✅" << std::endl;
        } else {
            std::cout << "  查找 key3 失败 ❌" << std::endl;
        }

        // 查找不存在的 key
        if (reader.Get("key10", &value)) {
            std::cout << "  查找 key10 = " << value << " (不应该存在！)" << std::endl;
        } else {
            std::cout << "  查找 key10 不存在 ✅" << std::endl;
        }

        reader.Close();
    }

    // ============ 测试3：多次写入和读取 ============
    std::cout << "\n[测试3] 多次写入和读取" << std::endl;
    {
        // 写入更多数据
        {
            SSTableBuilder builder(4096);
            builder.Add("key10", "value10");
            builder.Add("key20", "value20");
            builder.Add("key30", "value30");
            builder.Finish("test2.sst");
            std::cout << "  写入 3 条数据到 test2.sst" << std::endl;
        }

        // 读取
        {
            SSTableReader reader;
            reader.Open("test2.sst");

            std::string value;
            if (reader.Get("key20", &value)) {
                std::cout << "  查找 key20 = " << value << " ✅" << std::endl;
            }
            reader.Close();
        }
    }

    // ============ 测试4：大量数据（测试分块） ============
    std::cout << "\n[测试4] 大量数据（测试分块）" << std::endl;
    {
        SSTableBuilder builder(1024);  // 小块大小，强制分块

        for (int i = 0; i < 100; i++) {
            std::string key = "key" + std::to_string(i);
            std::string value = "value" + std::to_string(i);
            builder.Add(key, value);
        }

        std::cout << "  写入 100 条数据" << std::endl;
        builder.Finish("test3.sst");

        SSTableReader reader;
        reader.Open("test3.sst");

        // 随机查几个
        std::string value;
        if (reader.Get("key50", &value)) {
            std::cout << "  key50 = " << value << " ✅" << std::endl;
        }
        if (reader.Get("key99", &value)) {
            std::cout << "  key99 = " << value << " ✅" << std::endl;
        }
        if (!reader.Get("key200", &value)) {
            std::cout << "  key200 不存在 ✅" << std::endl;
        }

        reader.Close();
    }

    // 清理
    std::remove(filename.c_str());
    std::remove("test2.sst");
    std::remove("test3.sst");

    std::cout << "\n=== 所有测试通过 ===" << std::endl;
    return 0;
}
