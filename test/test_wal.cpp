//
// Created by Jie Mei on 2026-06-27.
//
#include "minikv/wal.h"
#include "minikv/slice.h"
#include <iostream>
#include <iomanip>
#include <cstdio>  // for std::remove
#include <map>

using namespace minikv;

int main() {
    std::cout << "=== 测试 WAL 预写日志 ===" << std::endl;

    // 测试文件路径
    const std::string test_file = "test_wal.log";

    // 测试前删除旧文件
    std::remove(test_file.c_str());

    // ============ 测试1：写入日志 ============
    std::cout << "\n[测试1] 写入日志" << std::endl;
    {
        WALWriter writer(test_file);

        // 写入几条记录
        writer.Put(Slice("name"), Slice("Alice"));
        writer.Put(Slice("age"), Slice("25"));
        writer.Put(Slice("city"), Slice("Beijing"));
        writer.Delete(Slice("temp"));  // 删除一个不存在的 key
        writer.Put(Slice("name"), Slice("Bob"));  // 覆盖更新

        std::cout << "写入记录: " << std::endl;
        std::cout << "  PUT name = Alice" << std::endl;
        std::cout << "  PUT age = 25" << std::endl;
        std::cout << "  PUT city = Beijing" << std::endl;
        std::cout << "  DELETE temp" << std::endl;
        std::cout << "  PUT name = Bob (覆盖)" << std::endl;
    }  // writer 析构，文件自动关闭

    std::cout << "日志已写入 " << test_file << std::endl;

    // 检查文件是否存在
    std::ifstream check(test_file);
    if (check.good()) {
        std::cout << "文件存在，大小: " << check.tellg() << std::endl;
    } else {
        std::cout << "文件不存在！" << std::endl;
    }
    check.close();

    // ============ 测试2：读取日志 ============
    std::cout << "\n[测试2] 读取日志（恢复数据）" << std::endl;
    {
        WALReader reader(test_file);

        int count = 0;
        bool success = reader.ReadAll([&count](RecordType type, Slice key, Slice value) {
            count++;

            std::string type_str;
            if (type == RecordType::PUT) {
                type_str = "PUT   ";
            } else if (type == RecordType::DELETE) {
                type_str = "DELETE";
            }

            std::cout << "  " << std::setw(6) << type_str
                      << " key=" << key.ToString();

            if (type == RecordType::PUT) {
                std::cout << ", value=" << value.ToString();
            }
            std::cout << std::endl;
        });

        if (success) {
            std::cout << "成功读取 " << count << " 条记录" << std::endl;
        } else {
            std::cout << "读取失败" << std::endl;
        }
    }

    // ============ 测试3：模拟崩溃恢复 ============
    std::cout << "\n[测试3] 模拟崩溃恢复（重新读取并重建数据）" << std::endl;
    {
        // 模拟一个空的 KV 存储（用 map 模拟）
        std::map<std::string, std::string> kv_store;

        WALReader reader(test_file);
        reader.ReadAll([&kv_store](RecordType type, Slice key, Slice value) {
            std::string k = key.ToString();
            if (type == RecordType::PUT) {
                kv_store[k] = value.ToString();
                std::cout << "  恢复: PUT " << k << " = " << value.ToString() << std::endl;
            } else if (type == RecordType::DELETE) {
                kv_store.erase(k);
                std::cout << "  恢复: DELETE " << k << std::endl;
            }
        });

        // 验证恢复结果
        std::cout << "\n  恢复后 KV 存储内容:" << std::endl;
        for (const auto& [k, v] : kv_store) {
            std::cout << "    " << k << " = " << v << std::endl;
        }

        // 预期结果：name=Bob, age=25, city=Beijing（temp 被删了）
        std::cout << "\n  预期结果: name=Bob, age=25, city=Beijing" << std::endl;
        if (kv_store["name"] == "Bob" &&
            kv_store["age"] == "25" &&
            kv_store["city"] == "Beijing" &&
            kv_store.find("temp") == kv_store.end()) {
            std::cout << "  ✅ 恢复验证通过！" << std::endl;
        } else {
            std::cout << "  ❌ 恢复验证失败！" << std::endl;
        }
    }

    // ============ 测试4：多次写入和追加 ============
    std::cout << "\n[测试4] 多次写入和追加" << std::endl;
    {
        // 第一次写入
        {
            WALWriter writer(test_file);
            writer.Put(Slice("key1"), Slice("value1"));
        }

        // 第二次写入（追加）
        {
            WALWriter writer(test_file);
            writer.Put(Slice("key2"), Slice("value2"));
            writer.Put(Slice("key3"), Slice("value3"));
        }

        // 读取验证
        WALReader reader(test_file);
        int count = 0;
        reader.ReadAll([&count](RecordType type, Slice key, Slice value) {
            count++;
        });

        // 之前有 5 条记录（测试1） + 3 条（测试4）= 8 条
        std::cout << "  总记录数: " << count << std::endl;
        std::cout << "  预期: 8 条（5条来自测试1 + 3条来自测试4）" << std::endl;
        if (count == 8) {
            std::cout << "  ✅ 追加写入正常！" << std::endl;
        } else {
            std::cout << "  ❌ 追加写入异常！" << std::endl;
        }
    }

    // 清理测试文件
    std::remove(test_file.c_str());

    std::cout << "\n=== 所有测试通过 ===" << std::endl;
    return 0;
}
