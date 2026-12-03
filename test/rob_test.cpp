#include "rob.h"

#include <gtest/gtest.h>

#include <stdexcept>

namespace {
ROBInstruction instruction(int id, ROBOp op = ROBOp::ALU, int destination = 1) {
    ROBInstruction result;
    result.instruction_id = id;
    result.pc = static_cast<std::uint64_t>(id) * 4;
    result.op = op;
    result.destination = destination;
    return result;
}
} // namespace

TEST(ROBTest, RejectsZeroCapacity) {
    EXPECT_THROW(ROB rob(0), std::invalid_argument);
}

TEST(ROBTest, DispatchEnforcesCapacity) {
    ROB rob(2);
    ROBTag first = INVALID_ROB_TAG;
    ROBTag second = INVALID_ROB_TAG;
    ROBTag rejected = 99;

    EXPECT_TRUE(rob.dispatch(instruction(1), first));
    EXPECT_TRUE(rob.dispatch(instruction(2), second));
    EXPECT_NE(first, second);
    EXPECT_TRUE(rob.full());
    EXPECT_FALSE(rob.dispatch(instruction(3), rejected));
    EXPECT_EQ(rejected, INVALID_ROB_TAG);
    EXPECT_EQ(rob.size(), 2u);
}

TEST(ROBTest, CommitsInProgramOrderAfterOutOfOrderWriteback) {
    ROB rob(4);
    ROBTag first = INVALID_ROB_TAG;
    ROBTag second = INVALID_ROB_TAG;
    ASSERT_TRUE(rob.dispatch(instruction(10, ROBOp::ALU, 3), first));
    ASSERT_TRUE(rob.dispatch(instruction(11, ROBOp::LOAD, 4), second));

    EXPECT_TRUE(rob.writeback(second, 0x2222));
    EXPECT_FALSE(rob.can_commit());
    ROBCommit result;
    EXPECT_FALSE(rob.commit(result));

    EXPECT_TRUE(rob.writeback(first, 0x1111));
    ASSERT_TRUE(rob.commit(result));
    EXPECT_EQ(result.tag, first);
    EXPECT_EQ(result.instruction.instruction_id, 10);
    EXPECT_EQ(result.instruction.destination, 3);
    EXPECT_EQ(result.value, 0x1111u);

    ASSERT_TRUE(rob.commit(result));
    EXPECT_EQ(result.tag, second);
    EXPECT_EQ(result.instruction.instruction_id, 11);
    EXPECT_EQ(result.value, 0x2222u);
    EXPECT_TRUE(rob.empty());
}

TEST(ROBTest, SupportsCompletionWithoutRegisterWriteback) {
    ROB rob(2);
    ROBTag store = INVALID_ROB_TAG;
    ASSERT_TRUE(rob.dispatch(instruction(20, ROBOp::STORE, -1), store));
    EXPECT_FALSE(rob.can_commit());
    EXPECT_TRUE(rob.mark_complete(store));
    EXPECT_FALSE(rob.mark_complete(store));

    ROBCommit result;
    ASSERT_TRUE(rob.commit(result));
    EXPECT_EQ(result.instruction.op, ROBOp::STORE);
    EXPECT_EQ(result.instruction.destination, -1);
    EXPECT_EQ(result.value, 0u);
}

TEST(ROBTest, FlushesYoungerEntriesAndRejectsTheirWriteback) {
    ROB rob(4);
    ROBTag older = INVALID_ROB_TAG;
    ROBTag branch = INVALID_ROB_TAG;
    ROBTag younger1 = INVALID_ROB_TAG;
    ROBTag younger2 = INVALID_ROB_TAG;
    ASSERT_TRUE(rob.dispatch(instruction(1), older));
    ASSERT_TRUE(rob.dispatch(instruction(2, ROBOp::BRANCH, -1), branch));
    ASSERT_TRUE(rob.dispatch(instruction(3), younger1));
    ASSERT_TRUE(rob.dispatch(instruction(4), younger2));

    EXPECT_EQ(rob.flush_younger_than(branch), 2u);
    EXPECT_EQ(rob.size(), 2u);
    EXPECT_TRUE(rob.contains(older));
    EXPECT_TRUE(rob.contains(branch));
    EXPECT_FALSE(rob.contains(younger1));
    EXPECT_FALSE(rob.contains(younger2));
    EXPECT_FALSE(rob.writeback(younger1, 123));

    ROBCommit result;
    EXPECT_FALSE(rob.commit(result));
    ASSERT_TRUE(rob.writeback(older, 10));
    ASSERT_TRUE(rob.commit(result));
    EXPECT_EQ(result.tag, older);
    EXPECT_FALSE(rob.can_commit());
    ASSERT_TRUE(rob.mark_complete(branch));
    ASSERT_TRUE(rob.commit(result));
    EXPECT_EQ(result.tag, branch);
}

TEST(ROBTest, ReusesCircularSlotsWithoutReusingTags) {
    ROB rob(2);
    ROBTag first = INVALID_ROB_TAG;
    ROBTag second = INVALID_ROB_TAG;
    ASSERT_TRUE(rob.dispatch(instruction(1), first));
    ASSERT_TRUE(rob.dispatch(instruction(2), second));
    ASSERT_TRUE(rob.writeback(first, 1));

    ROBCommit result;
    ASSERT_TRUE(rob.commit(result));
    ROBTag third = INVALID_ROB_TAG;
    ASSERT_TRUE(rob.dispatch(instruction(3), third));
    EXPECT_NE(third, first);
    EXPECT_FALSE(rob.writeback(first, 99));

    ASSERT_TRUE(rob.writeback(second, 2));
    ASSERT_TRUE(rob.commit(result));
    EXPECT_EQ(result.tag, second);
    ASSERT_TRUE(rob.writeback(third, 3));
    ASSERT_TRUE(rob.commit(result));
    EXPECT_EQ(result.tag, third);
    EXPECT_TRUE(rob.empty());
}

TEST(ROBTest, FullFlushAllowsNewDispatch) {
    ROB rob(3);
    ROBTag tags[3]{};
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(rob.dispatch(instruction(i), tags[i]));
    }
    rob.flush();
    EXPECT_TRUE(rob.empty());
    EXPECT_FALSE(rob.contains(tags[0]));

    ROBTag next = INVALID_ROB_TAG;
    EXPECT_TRUE(rob.dispatch(instruction(4), next));
    EXPECT_NE(next, tags[0]);
}
