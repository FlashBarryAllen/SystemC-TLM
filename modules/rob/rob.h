#ifndef ROB_H
#define ROB_H

#include <cstddef>
#include <cstdint>
#include <vector>

using ROBTag = std::uint64_t;
constexpr ROBTag INVALID_ROB_TAG = 0;

enum class ROBOp {
    ALU,
    LOAD,
    STORE,
    BRANCH,
    OTHER
};

struct ROBInstruction {
    int instruction_id = -1;
    std::uint64_t pc = 0;
    ROBOp op = ROBOp::OTHER;
    int destination = -1; // -1 means the instruction does not write a register.
};

struct ROBCommit {
    ROBTag tag = INVALID_ROB_TAG;
    ROBInstruction instruction{};
    std::uint32_t value = 0;
};

// A cycle-independent reorder buffer model. Dispatch and writeback may happen
// out of order; commit always retires the oldest completed instruction.
class ROB {
public:
    explicit ROB(std::size_t capacity = 16);

    bool dispatch(const ROBInstruction& instruction, ROBTag& tag_out);
    bool writeback(ROBTag tag, std::uint32_t value);
    bool mark_complete(ROBTag tag);

    bool can_commit() const noexcept;
    bool commit(ROBCommit& committed);

    // Keep the branch and older entries, discarding younger entries.
    // Returns the number discarded; returns 0 if the branch tag is absent.
    std::size_t flush_younger_than(ROBTag branch_tag);
    void flush();

    bool contains(ROBTag tag) const noexcept;
    bool empty() const noexcept;
    bool full() const noexcept;
    std::size_t size() const noexcept;
    std::size_t capacity() const noexcept;
    void dump_status() const;

private:
    struct Entry {
        ROBTag tag = INVALID_ROB_TAG;
        ROBInstruction instruction{};
        std::uint32_t value = 0;
        bool complete = false;
    };

    Entry* find_entry(ROBTag tag) noexcept;
    const Entry* find_entry(ROBTag tag) const noexcept;

    std::vector<Entry> m_entries;
    std::size_t m_head = 0;
    std::size_t m_tail = 0;
    std::size_t m_count = 0;
    ROBTag m_next_tag = 1;
};

#endif // ROB_H
