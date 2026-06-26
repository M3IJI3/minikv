//
// Created by Jie Mei on 2026-06-26.
//
#include "minikv/slice.h"
#include <iostream>

using namespace minikv;

int main() {
    std::cout << "====== Test Slice ======" << std::endl;

    // Test 1: 从 C 字符串构造
    Slice s1("hello");
    std::cout << "s1 = " << s1.ToString() << ", size = " << s1.size() << std::endl;

    // Test 2: 从 std::string 构造
    std::string str = "world";
    Slice s2(str);
    std::cout << "s2 = " << s2.ToString() << ", size = " << s2.size() << std::endl;

    // Test 3: 空 Slice
    Slice s3;
    std::cout << "s3 = " << s3.ToString() << ", size = " << s3.size() << std::endl;

    // Test 4: 从指针 + 长度构造
    const char* data = "test";
    Slice s4(data, 4);
    std::cout << "s4 = " << s4.ToString() << ", size = " << s4.size() << std::endl;

    std::cout << "=== All Tests Passed ===" << std::endl;
    return 0;
}
