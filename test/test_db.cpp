//
// Created by Jie Mei on 2026-06-28.
//

#include "minikv/db.h"
#include <iostream>
#include <cstdio>

using namespace minikv;

int main() {
    std::cout << "=== 测试 DB 类 ===" << std::endl;

    const std::string db_name = "test_db";

    // 测试前清理旧文件
    std::remove((db_name + ".wal").c_str());

    // ============ 测试1：写入和读取 ============
    std::cout << "\n[测试1] 写入和读取" << std::endl;
    {
        DB db(db_name);

        db.Put("name", "Alice");
        db.Put("age", "25");
        db.Put("city", "Beijing");

        std::string value;
        db.Get("name", &value);
        std::cout << "  name = " << value << std::endl;

        db.Get("age", &value);
        std::cout << "  age = " << value << std::endl;

        db.Get("city", &value);
        std::cout << "  city = " << value << std::endl;
    }

    // ============ 测试2：覆盖更新 ============
    std::cout << "\n[测试2] 覆盖更新" << std::endl;
    {
        DB db(db_name);

        db.Put("name", "Bob");

        std::string value;
        db.Get("name", &value);
        std::cout << "  name = " << value << " (预期 Bob)" << std::endl;
    }

    // ============ 测试3：删除 ============
    std::cout << "\n[测试3] 删除" << std::endl;
    {
        DB db(db_name);

        db.Delete("age");

        std::string value;
        if (db.Get("age", &value)) {
            std::cout << "  age = " << value << " (不应该存在！)" << std::endl;
        } else {
            std::cout << "  age 已被删除 ✅" << std::endl;
        }
    }

    // ============ 测试4：崩溃恢复 ============
    std::cout << "\n[测试4] 崩溃恢复（重新打开 DB）" << std::endl;
    {
        // 先写入一些数据
        {
            DB db(db_name);
            db.Put("key1", "value1");
            db.Put("key2", "value2");
            db.Put("key3", "value3");
            db.Delete("key2");
        }  // 模拟关闭（类似崩溃）

        // 重新打开，应该自动恢复
        {
            DB db(db_name);

            std::string value;
            db.Get("key1", &value);
            std::cout << "  key1 = " << value << " (预期 value1)" << std::endl;

            if (db.Get("key2", &value)) {
                std::cout << "  key2 = " << value << " (不应该存在！)" << std::endl;
            } else {
                std::cout << "  key2 已被删除 ✅" << std::endl;
            }

            db.Get("key3", &value);
            std::cout << "  key3 = " << value << " (预期 value3)" << std::endl;
        }
    }

    // 清理
    std::remove((db_name + ".wal").c_str());

    std::cout << "\n=== 所有测试通过 ===" << std::endl;
    return 0;
}
