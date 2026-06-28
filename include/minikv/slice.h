//
// Created by Jie Mei on 2026-06-26.
//
#pragma once

#include <string>
#include <cstring>

namespace minikv {
    /**
     * Slice 是一个轻量级的字符串视图
     * 它不拥有数据, 只持有指针和长度, 避免拷贝
     *
     * 类比: std::string_view
     */
    class Slice {
    public:
        // 默认构造: 指向空字符串
        Slice() : data_(""), size_(0) {}

        // 从 C 字符串构造 (自动计算长度)
        Slice(const char* s) : data_(s), size_(std::strlen(s)) {}

        // 从 C 字符串 + 长度构造
        Slice(const std::string& s, size_t size) : data_(s.data()), size_(size) {}

        // 从 std::string 构造
        Slice(const std::string& s) : data_(s.data()), size_(s.size()) {}

        // 获取数据指针
        const char* data() const { return data_; }

        // 获取长度
        size_t size() const { return size_; }

        // 判断是否为空
        bool empty() const { return size_ == 0; }

        // 转为 std::string (会拷贝数据)
        std::string ToString() const { return std::string(data_, size_); }

        // 比较运算符
        bool operator==(const Slice& other) const {
            if (size_ != other.size_) return false;
            return memcmp(data_, other.data_, size_) == 0;
        }

        bool operator!=(const Slice& other) const {
            return !(*this == other);
        }

        bool operator<(const Slice& other) const {
            size_t min_len = (size_ < other.size_) ? size_ : other.size_;
            int cmp = memcmp(data_, other.data_, min_len);
            if (cmp == 0) {
                return size_ < other.size_;
            }
            return cmp < 0;
        }

        bool operator>(const Slice& other) const {
            return other < *this;
        }

        bool operator<=(const Slice& other) const {
            return !(*this > other);
        }

        bool operator>=(const Slice& other) const {
            return !(*this < other);
        }

    private:
        const char* data_;  // 数据的起始位置, 指向第一个元素 (不拥有所有权)
        size_t size_;       // 数据长度
    };
}