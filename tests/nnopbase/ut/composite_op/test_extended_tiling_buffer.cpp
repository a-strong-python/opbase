/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 * This program is free software, you can redistribute it and/or modify it under the terms and conditions of
 * CANN Open Software License Agreement Version 2.0 (the "License").
 * Please refer to the License for details. You may not use this file except in compliance with the License.
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER EXPRESS OR IMPLIED,
 * INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE.
 * See LICENSE in the root of the software repository for the full text of the License.
 */

#include "gtest/gtest.h"
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

#include "op_ctx_def.h"

using namespace op::internal;

class ExtendedTilingBufferTest : public testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}
};

// 测试基本初始化
TEST_F(ExtendedTilingBufferTest, TestInit)
{
    ExtendedTilingBuffer buffer;
    EXPECT_EQ(buffer.Init(1024), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.Capacity(), 1024);
    EXPECT_EQ(buffer.ArgsSize(), 0);
    EXPECT_EQ(buffer.TilingDataOffset(), 0);
}

// 测试 args 写入和读取
TEST_F(ExtendedTilingBufferTest, TestAppendArgs)
{
    ExtendedTilingBuffer buffer;
    ASSERT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

    // 写入数据到 args 区域
    int data1 = 12345;
    EXPECT_EQ(buffer.AppendArgs(&data1, sizeof(data1)), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.ArgsSize(), sizeof(data1));

    // 验证数据
    int *readData = static_cast<int *>(buffer.ArgsData());
    EXPECT_EQ(*readData, 12345);

    // 再写入一些数据
    int data2 = 67890;
    EXPECT_EQ(buffer.AppendArgs(&data2, sizeof(data2)), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.ArgsSize(), sizeof(data1) + sizeof(data2));

    // 验证第二个数据
    int *readData2 = static_cast<int *>(static_cast<void *>(static_cast<uint8_t *>(buffer.ArgsData()) + sizeof(data1)));
    EXPECT_EQ(*readData2, 67890);
}

// 测试 tiling data 写入和读取
TEST_F(ExtendedTilingBufferTest, TestAppendTilingData)
{
    ExtendedTilingBuffer buffer;
    ASSERT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

    // 预留 args 空间
    EXPECT_EQ(buffer.SeekArgs(100, std::ios_base::beg), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.ArgsSize(), 100);

    // 初始化 tiling data 区域
    EXPECT_EQ(buffer.Seek(0, std::ios_base::beg), ACLNN_SUCCESS);

    // 写入 tiling data
    int tilingData = 99999;
    EXPECT_EQ(buffer.Append(&tilingData, sizeof(tilingData)), ACLNN_SUCCESS);

    // 验证 tiling data
    int *readTilingData = static_cast<int *>(buffer.Data());
    EXPECT_EQ(*readTilingData, 99999);
}

// 测试 SeekArgs 功能
TEST_F(ExtendedTilingBufferTest, TestSeekArgs)
{
    ExtendedTilingBuffer buffer;
    ASSERT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

    // 从开始位置 seek
    EXPECT_EQ(buffer.SeekArgs(50, std::ios_base::beg), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.ArgsSize(), 50);

    // 从当前位置 seek
    EXPECT_EQ(buffer.SeekArgs(50, std::ios_base::cur), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.ArgsSize(), 100);

    // 从末尾位置 seek
    EXPECT_EQ(buffer.SeekArgs(-50, std::ios_base::end), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.ArgsSize(), 50);
}

// 测试 args 自动扩容
TEST_F(ExtendedTilingBufferTest, TestArgsAutoEnlarge)
{
    ExtendedTilingBuffer buffer;
    size_t initialSize = 256;
    ASSERT_EQ(buffer.Init(initialSize), ACLNN_SUCCESS);

    // 先写入一些 tiling data
    EXPECT_EQ(buffer.SeekArgs(100, std::ios_base::beg), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.Seek(0, std::ios_base::beg), ACLNN_SUCCESS);

    int tilingData = 11111;
    EXPECT_EQ(buffer.Append(&tilingData, sizeof(tilingData)), ACLNN_SUCCESS);
    void *oldTilingDataPtr = buffer.Data();

    // 写入超过初始预留空间的 args 数据，触发自动扩容
    size_t largeDataSize = 200;  // 超过初始预留的 100 字节
    std::vector<char> largeData(largeDataSize, 'X');
    EXPECT_EQ(buffer.SeekArgs(0, std::ios_base::beg), ACLNN_SUCCESS);  // 重置到开始
    EXPECT_EQ(buffer.AppendArgs(largeData.data(), largeDataSize), ACLNN_SUCCESS);

    // 验证扩容后缓冲区变大了
    EXPECT_GT(buffer.Capacity(), initialSize);

    // 验证 args 数据正确
    char *readData = static_cast<char *>(buffer.ArgsData());
    for (size_t i = 0; i < largeDataSize; i++) {
        EXPECT_EQ(readData[i], 'X');
    }

    // 验证 tiling data 被正确移动
    int *newTilingDataPtr = static_cast<int *>(buffer.Data());
    EXPECT_EQ(*newTilingDataPtr, 11111);
}

// 测试 tiling data 自动扩容
TEST_F(ExtendedTilingBufferTest, TestTilingDataAutoEnlarge)
{
    ExtendedTilingBuffer buffer;
    size_t initialSize = 256;
    ASSERT_EQ(buffer.Init(initialSize), ACLNN_SUCCESS);

    // 写入超过初始容量的 tiling data
    size_t largeDataSize = 512;  // 超过初始 256 字节
    std::vector<char> largeData(largeDataSize, 'Y');
    EXPECT_EQ(buffer.Append(largeData.data(), largeDataSize), ACLNN_SUCCESS);

    // 验证扩容后缓冲区变大了
    EXPECT_GE(buffer.Capacity(), largeDataSize);

    // 验证数据正确
    char *readData = static_cast<char *>(buffer.Data());
    for (size_t i = 0; i < largeDataSize; i++) {
        EXPECT_EQ(readData[i], 'Y');
    }
}

// 测试重置功能
TEST_F(ExtendedTilingBufferTest, TestReset)
{
    ExtendedTilingBuffer buffer;
    ASSERT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

    // 写入一些数据
    int data = 123;
    EXPECT_EQ(buffer.AppendArgs(&data, sizeof(data)), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.Append(&data, sizeof(data)), ACLNN_SUCCESS);

    // 重置
    buffer.Reset();
    EXPECT_EQ(buffer.ArgsSize(), 0);
    EXPECT_EQ(buffer.TilingDataOffset(), 0);
}

// 测试多线程安全性
TEST_F(ExtendedTilingBufferTest, TestMultiThread)
{
    constexpr int threadCount = 10;
    std::vector<std::thread> threads;

    for (int i = 0; i < threadCount; i++) {
        threads.emplace_back([i]() {
            ExtendedTilingBuffer buffer;
            EXPECT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

            // 每个线程写入不同的数据
            int threadData = i * 1000;
            EXPECT_EQ(buffer.AppendArgs(&threadData, sizeof(threadData)), ACLNN_SUCCESS);

            // 验证数据
            int *readData = static_cast<int *>(buffer.ArgsData());
            EXPECT_EQ(*readData, i * 1000);
        });
    }

    for (auto &t : threads) {
        t.join();
    }
}

// 测试混合使用 args 和 tiling data
TEST_F(ExtendedTilingBufferTest, TestMixedArgsAndTiling)
{
    ExtendedTilingBuffer buffer;
    ASSERT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

    // 写入 args 数据
    int argsData1 = 111;
    EXPECT_EQ(buffer.AppendArgs(&argsData1, sizeof(argsData1)), ACLNN_SUCCESS);

    // 初始化 tiling data 区域
    EXPECT_EQ(buffer.Seek(0, std::ios_base::beg), ACLNN_SUCCESS);
    int tilingData = 222;
    EXPECT_EQ(buffer.Append(&tilingData, sizeof(tilingData)), ACLNN_SUCCESS);

    // 再写入更多 args 数据（在 tiling data 之前）
    EXPECT_EQ(buffer.SeekArgs(sizeof(argsData1), std::ios_base::beg), ACLNN_SUCCESS);
    int argsData2 = 333;
    EXPECT_EQ(buffer.AppendArgs(&argsData2, sizeof(argsData2)), ACLNN_SUCCESS);

    // 验证所有数据
    int *args1 = static_cast<int *>(buffer.ArgsData());
    EXPECT_EQ(*args1, 111);

    int *args2 = static_cast<int *>(static_cast<void *>(static_cast<uint8_t *>(buffer.ArgsData()) + sizeof(argsData1)));
    EXPECT_EQ(*args2, 333);

    int *tiling = static_cast<int *>(buffer.Data());
    EXPECT_EQ(*tiling, 222);
}

// 测试大数据量扩容
TEST_F(ExtendedTilingBufferTest, TestLargeDataEnlarge)
{
    ExtendedTilingBuffer buffer;
    ASSERT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

    // 预留 args 空间
    EXPECT_EQ(buffer.SeekArgs(512, std::ios_base::beg), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.Seek(0, std::ios_base::beg), ACLNN_SUCCESS);

    // 写入大量 tiling data 触发扩容
    size_t largeSize = 2048;
    std::vector<int> largeData(largeSize / sizeof(int), 12345);
    EXPECT_EQ(buffer.Append(largeData.data(), largeSize), ACLNN_SUCCESS);

    // 验证扩容成功
    EXPECT_GE(buffer.Capacity(), 512 + largeSize);

    // 验证数据完整性
    int *readData = static_cast<int *>(buffer.Data());
    for (size_t i = 0; i < largeSize / sizeof(int); i++) {
        EXPECT_EQ(readData[i], 12345);
    }
}

// 测试边界条件 - 空数据
TEST_F(ExtendedTilingBufferTest, TestEmptyData)
{
    ExtendedTilingBuffer buffer;
    ASSERT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

    // 写入空数据应该成功
    char dummy = 'A';
    EXPECT_EQ(buffer.AppendArgs(&dummy, 0), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.ArgsSize(), 0);

    EXPECT_EQ(buffer.Append(&dummy, 0), ACLNN_SUCCESS);
    EXPECT_EQ(buffer.TilingDataOffset(), 0);
}

// 测试 Seek 到负位置应该失败
TEST_F(ExtendedTilingBufferTest, TestInvalidSeek)
{
    ExtendedTilingBuffer buffer;
    ASSERT_EQ(buffer.Init(1024), ACLNN_SUCCESS);

    // Seek 到负位置
    EXPECT_NE(buffer.SeekArgs(-100, std::ios_base::beg), ACLNN_SUCCESS);

    // Seek 到超过容量的位置应该触发扩容
    EXPECT_EQ(buffer.SeekArgs(2048, std::ios_base::beg), ACLNN_SUCCESS);
    EXPECT_GE(buffer.Capacity(), 2048);
}
