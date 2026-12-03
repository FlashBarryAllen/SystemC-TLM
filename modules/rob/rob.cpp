#include "rob.h"

#include <iostream>
#include <stdexcept>

namespace {
const char* op_name(ROBOp op) {
    switch (op) {
    case ROBOp::ALU: return "ALU";
    case ROBOp::LOAD: return "LOAD";
    case ROBOp::STORE: return "STORE";
    case ROBOp::BRANCH: return "BRANCH";
    case ROBOp::OTHER: return "OTHER";
    }
    return "UNKNOWN";
}
} // namespace

ROB::ROB(std::size_t capacity) : m_entries(capacity) {
    if (capacity == 0) {
        throw std::invalid_argument("ROB capacity must be greater than zero");
    }
}

bool ROB::dispatch(const ROBInstruction& instruction, ROBTag& tag_out) {
    tag_out = INVALID_ROB_TAG;
    if (full()) {
        return false;
    }

    ROBTag tag = INVALID_ROB_TAG;
    do {
        tag = m_next_tag++;
    } while (tag == INVALID_ROB_TAG || find_entry(tag) != nullptr);

    Entry& entry = m_entries[m_tail];
    entry.tag = tag;
    entry.instruction = instruction;
    entry.value = 0;
    entry.complete = false;

    tag_out = tag;
    m_tail = (m_tail + 1) % m_entries.size();
    ++m_count;
    return true;
}

bool ROB::writeback(ROBTag tag, std::uint32_t value) {
    Entry* entry = find_entry(tag);
    if (entry == nullptr || entry->complete) {
        return false;
    }
    entry->value = value;
    entry->complete = true;
    return true;
}

bool ROB::mark_complete(ROBTag tag) {
    Entry* entry = find_entry(tag);
    if (entry == nullptr || entry->complete) {
        return false;
    }
    entry->complete = true;
    return true;
}

bool ROB::can_commit() const noexcept {
    return m_count != 0 && m_entries[m_head].complete;
}

bool ROB::commit(ROBCommit& committed) {
    committed = ROBCommit{};
    if (!can_commit()) {
        return false;
    }

    const Entry& entry = m_entries[m_head];
    committed.tag = entry.tag;
    committed.instruction = entry.instruction;
    committed.value = entry.value;

    m_entries[m_head] = Entry{};
    m_head = (m_head + 1) % m_entries.size();
    --m_count;
    if (m_count == 0) {
        m_tail = m_head;
    }
    return true;
}

std::size_t ROB::flush_younger_than(ROBTag branch_tag) {
    std::size_t branch_offset = 0;
    while (branch_offset < m_count) {
        const std::size_t index = (m_head + branch_offset) % m_entries.size();
        if (m_entries[index].tag == branch_tag) {
            const std::size_t removed = m_count - branch_offset - 1;
            for (std::size_t i = 1; i <= removed; ++i) {
                const std::size_t younger_index =
                    (m_head + branch_offset + i) % m_entries.size();
                m_entries[younger_index] = Entry{};
            }
            m_count = branch_offset + 1;
            m_tail = (m_head + m_count) % m_entries.size();
            return removed;
        }
        ++branch_offset;
    }
    return 0;
}

void ROB::flush() {
    for (std::size_t i = 0; i < m_count; ++i) {
        m_entries[(m_head + i) % m_entries.size()] = Entry{};
    }
    m_count = 0;
    m_tail = m_head;
}

ROB::Entry* ROB::find_entry(ROBTag tag) noexcept {
    if (tag == INVALID_ROB_TAG) {
        return nullptr;
    }
    for (std::size_t i = 0; i < m_count; ++i) {
        Entry& entry = m_entries[(m_head + i) % m_entries.size()];
        if (entry.tag == tag) {
            return &entry;
        }
    }
    return nullptr;
}

const ROB::Entry* ROB::find_entry(ROBTag tag) const noexcept {
    if (tag == INVALID_ROB_TAG) {
        return nullptr;
    }
    for (std::size_t i = 0; i < m_count; ++i) {
        const Entry& entry = m_entries[(m_head + i) % m_entries.size()];
        if (entry.tag == tag) {
            return &entry;
        }
    }
    return nullptr;
}

bool ROB::contains(ROBTag tag) const noexcept {
    return find_entry(tag) != nullptr;
}

bool ROB::empty() const noexcept {
    return m_count == 0;
}

bool ROB::full() const noexcept {
    return m_count == m_entries.size();
}

std::size_t ROB::size() const noexcept {
    return m_count;
}

std::size_t ROB::capacity() const noexcept {
    return m_entries.size();
}

void ROB::dump_status() const {
    std::cout << "--- ROB (" << m_count << "/" << m_entries.size() << ") ---\n";
    for (std::size_t i = 0; i < m_count; ++i) {
        const Entry& entry = m_entries[(m_head + i) % m_entries.size()];
        std::cout << "Tag " << entry.tag
                  << ": inst " << entry.instruction.instruction_id
                  << " pc 0x" << std::hex << entry.instruction.pc << std::dec
                  << " op " << op_name(entry.instruction.op)
                  << " dst " << entry.instruction.destination
                  << " value " << entry.value
                  << " " << (entry.complete ? "complete" : "pending")
                  << '\n';
    }
    std::cout << "--------------------------\n";
}
