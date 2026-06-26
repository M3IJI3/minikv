//
// Created by Jie Mei on 2026-06-26.
//
#pragma once

#include <atomic>
#include <cstdlib>
#include <random>

namespace minikv {
    /**
     * 跳表节点
     * 每个节点存储一个 Key-Value 对, 以及指向下一层节点的指针数组
     */
    template <typename Key, typename Value>
    struct SkipListNode {
        Key key;
        Value value;
        // atomic: 原子性, 每个指针的读写操作不会被其他线程打断
        std::atomic<SkipListNode*> next_[1]; // 柔性数组

        SkipListNode(const Key& k, const Value& v) : key(k), value(v) { // next 指针会在分配是统一初始化 }
    };
};
    /**
     * 跳表实现
     */
    template <typename Key, typename Value>
    class SkipList {
    public:
        // 构造函数: 最大层数默认 12
        explicit SkipList(int max_height = 12);

        // 析构函数: 释放所有节点
        ~SkipList();

        // 插入键值对
        void Insert(const Key& key, const Value& value);

        // 根据键查找值
        bool Get(const Key& key, Value* value) const;

        // 删除键
        void Delete(const Key& key);

    private:
        int max_height_;                    // 最大层数
        SkipListNode<Key, Value>* head_;    // 头节点 (dummy)
        std::mt19937 rng_;                  // 随机数生成器

        // 创建新节点
        SkipListNode<Key, Value>* NewNode(const Key& key, const Value& value, int level);

        // 随机生成层数 (1 到 max_height_)
        int RandomHeight();

        // 查找小于 key 的最大节点, 记录每层的前驱节点
        void FindLessThan(const Key& key, SkipListNode<Key, Value>** prev) const;
    };
}