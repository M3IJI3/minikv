//
// Created by Jie Mei on 2026-06-30.
//
#pragma once

#include "slice.h"
#include <string>
#include <vector>
#include <fstream>   // ← 新增！

namespace minikv {

    // ============================================================
    // SSTableBuilder
    // ============================================================
    class SSTableBuilder {
    public:
        explicit SSTableBuilder(size_t block_size = 4096);
        void Add(const Slice& key, const Slice& value);
        void Finish(const std::string& filename);
        size_t Count() const { return count_; }

    private:
        struct DataBlock {
            std::string data;
            std::string last_key;
            size_t offset;
        };

        size_t block_size_;
        size_t count_;
        DataBlock current_block_;
        std::vector<DataBlock> blocks_;

        void FinishBlock();
        void WriteBlock(const DataBlock& block, std::ofstream& file);
    };

    // ============================================================
    // SSTableReader
    // ============================================================
    class SSTableReader {
    public:
        bool Open(const std::string& filename);
        bool Get(const Slice& key, std::string* value);
        void Close();
        size_t Count() const { return num_entries_; }

    private:
        struct IndexEntry {
            std::string last_key;
            uint64_t offset;
        };

        std::ifstream file_;
        std::vector<IndexEntry> index_;
        size_t num_entries_ = 0;
        uint64_t index_offset_ = 0;

        bool ReadFooter();
        bool ReadIndex();
        bool GetFromBlock(uint64_t offset, const Slice& key, std::string* value);
    };

} // namespace minikv