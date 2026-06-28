//
// Created by Jie Mei on 2026-06-26.
//
#include "minikv/slice.h"
#include "minikv/skiplist.h"
#include <cstring>
#include <iostream>

namespace minikv {
    // ============ 构造函数 ============
    template<typename Key, typename Value>
    SkipList<Key, Value>::SkipList(int max_height) : max_height_(max_height), rng_(std::random_device{}()) {
        head_ = NewNode(Key(), Value(), max_height_);
    }

    // ============ 析构函数 ============
    template<typename Key, typename Value>
    SkipList<Key, Value>::~SkipList() {
        // .load(std::memory_order_relaxed)：原子操作，从原子变量中读取值（next_[0] 是 std::atomic 类型）
        SkipListNode<Key, Value>* cur = head_->next_[0].load(std::memory_order_relaxed);
        while (cur) {
            SkipListNode<Key, Value>* next = cur->next_[0].load(std::memory_order_relaxed);
            // 析构 key 和 value
            cur->key.~Key();
            cur->value.~Value();
            // malloc → 必须用 free 释放
            // new → 必须用 delete 释放
            std::free(cur);
            cur = next;
        }
        std::free(head_);
    }

    // ============ 创建新节点 ============
    template<typename Key, typename Value>
    SkipListNode<Key, Value>* SkipList<Key, Value>::NewNode(const Key& key, const Value& value, int level) {
        // 每个节点默认需要的内存大小
        size_t size = sizeof(SkipListNode<Key, Value>) +
                      sizeof(std::atomic<SkipListNode<Key, Value>*>) * (level - 1);

        SkipListNode<Key, Value>* node = (SkipListNode<Key, Value>*) std::malloc(size);

        // placement new 构造对象
        // 在已经分配好的内存地址上构造对象, 而不是分配新内存
        new (&node->key) Key(key);
        new (&node->value) Value(value);;

        for (int i = 0 ; i < level ; i++) {
            node->next_[i].store(nullptr, std::memory_order_relaxed);
        }

        return node;
    }

    // ============ 随机生成层数 ============
    template<typename Key, typename Value>
    int SkipList<Key, Value>::RandomHeight() {
        int height = 1;  // 每个节点至少有第 0 层
        while (height < max_height_ && (rng_() % 4) == 0) { // 25% 概率升层
            height++;    // 层数加1
        }
        return height;
    }

    // ============ 查找小于 key 的最大节点 ============
    template<typename Key, typename Value>
    void SkipList<Key, Value>::FindLessThan(const Key &key, SkipListNode<Key, Value> **prev) const {
        SkipListNode<Key, Value>* cur = head_;

        for (int i = max_height_ - 1 ; i >= 0 ; i--) {
            while (true) {
                SkipListNode<Key, Value>* next = cur->next_[i].load(std::memory_order_relaxed);
                if (next && next->key < key) {
                    cur = next;
                } else {
                    break;
                }
            }
            prev[i] = cur;  // 记录每一层第一个小于 key 的节点并保存
        }
    }

    // ============ 插入一个节点 ============
    template<typename Key, typename Value>
    void SkipList<Key, Value>::Insert(const Key& key, const Value& value) {

        // 分配前驱节点
        SkipListNode<Key, Value>** prev = new SkipListNode<Key, Value>*[max_height_];

        // 查找前驱节点
        FindLessThan(key, prev);

        // 检查 key 是否已存在 (在第 0 层检查)
        SkipListNode<Key, Value>* next = prev[0]->next_[0].load(std::memory_order_relaxed);
        if (next && next->key == key) {
            next->value = value;
            delete[] prev;
            return;
        }

        // key 不存在, 插入新节点
        int level = RandomHeight();

        // 创建新节点
        SkipListNode<Key, Value>* node = NewNode(key, value, level);

        // 在每一层插入新节点
        for (int i = 0 ; i < level ; i++) {
            node->next_[i].store(prev[i]->next_[i].load(std::memory_order_acquire), std::memory_order_relaxed);

            // 前驱指向新节点
            prev[i]->next_[i].store(node, std::memory_order_release);
        }

        delete[] prev;
    }

    // ============ 查找指定节点 ============
    template<typename Key, typename Value>
    bool SkipList<Key, Value>::Get(const Key &key, Value* value) const {
        // 从最高层开始查找
        SkipListNode<Key, Value>* cur = head_;

        for (int i = max_height_ - 1 ; i >= 0 ; i--) {
            while (true) {
                SkipListNode<Key, Value>* next = cur->next_[i].load(std::memory_order_acquire);

                if (next && next->key < key) {
                    cur = next;
                } else {
                    break;
                }
            }
        }

        // 现在 cur 是第 0 层小于 key 的最大节点
        SkipListNode<Key, Value>* target = cur->next_[0].load(std::memory_order_acquire);
        if (target && target->key == key) {
            *value = target->value;
            return true;
        }
        return false;
    }

    // ============ 删除指定节点 ============
    template<typename Key, typename Value>
    void SkipList<Key, Value>::Delete(const Key& key) {
        // 分配前驱数组
        SkipListNode<Key, Value>** prev = new SkipListNode<Key, Value>*[max_height_];

        // 查找前驱节点
        FindLessThan(key, prev);

        // 检查 key 是否存在
        SkipListNode<Key, Value>* target = prev[0]->next_[0].load(std::memory_order_acquire);
        if (!target || !(target->key == key)) {
            // key 不存在
            delete[] prev;
            return;
        }

        // 在每一层删除 target
        for (int i = max_height_ - 1 ; i >= 0 ; i--) {
            SkipListNode<Key, Value>* next = prev[i]->next_[i].load(std::memory_order_acquire);
            if (next == target) {
                prev[i]->next_[i].store(target->next_[i].load(std::memory_order_acquire), std::memory_order_release);
            }
        }

        // 释放 target 的内存
        target->key.~Key();
        target->value.~Value();
        std::free(target);

        delete[] prev;
    }

    // ============ 显式实例化（暂时先注释掉） ============
    template class minikv::SkipList<int, int>;
    template class minikv::SkipList<Slice, Slice>;
    template class minikv::SkipList<std::string, std::string>;
}