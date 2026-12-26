#include "FfmpegRaii.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>

namespace keymist::media::ffmpeg::detail
{
namespace
{

TEST(FfmpegRaii, WrappersAreMoveOnly)
{
    static_assert(!std::is_copy_constructible_v<FormatContext>);
    static_assert(!std::is_copy_assignable_v<FormatContext>);
    static_assert(std::is_move_constructible_v<FormatContext>);
    static_assert(std::is_move_assignable_v<FormatContext>);

    static_assert(!std::is_copy_constructible_v<CodecContext>);
    static_assert(!std::is_copy_assignable_v<CodecContext>);
    static_assert(std::is_move_constructible_v<CodecContext>);
    static_assert(std::is_move_assignable_v<CodecContext>);

    static_assert(!std::is_copy_constructible_v<Dictionary>);
    static_assert(!std::is_copy_assignable_v<Dictionary>);
    static_assert(std::is_move_constructible_v<Dictionary>);
    static_assert(std::is_move_assignable_v<Dictionary>);

    static_assert(!std::is_copy_constructible_v<Packet>);
    static_assert(!std::is_copy_assignable_v<Packet>);
    static_assert(std::is_move_constructible_v<Packet>);
    static_assert(std::is_move_assignable_v<Packet>);

    static_assert(!std::is_copy_constructible_v<Frame>);
    static_assert(!std::is_copy_assignable_v<Frame>);
    static_assert(std::is_move_constructible_v<Frame>);
    static_assert(std::is_move_assignable_v<Frame>);

    static_assert(!std::is_copy_constructible_v<BufferRef>);
    static_assert(!std::is_copy_assignable_v<BufferRef>);
    static_assert(std::is_move_constructible_v<BufferRef>);
    static_assert(std::is_move_assignable_v<BufferRef>);

    SUCCEED();
}

TEST(FfmpegRaii, FormatContextOwnsAllocationAndMovesOwnership)
{
    FormatContext context = FormatContext::allocate();
    ASSERT_TRUE(context);
    ASSERT_NE(context.get(), nullptr);
    EXPECT_FALSE(context.isOpen());

    AVFormatContext *const pointer = context.get();
    FormatContext moved(std::move(context));
    EXPECT_TRUE(moved);
    EXPECT_EQ(moved.get(), pointer);
    EXPECT_FALSE(context);
    EXPECT_EQ(context.get(), nullptr);

    FormatContext assigned;
    assigned = std::move(moved);
    EXPECT_TRUE(assigned);
    EXPECT_EQ(assigned.get(), pointer);
    EXPECT_FALSE(moved);

    assigned.reset();
    EXPECT_FALSE(assigned);
    EXPECT_EQ(assigned.get(), nullptr);

    // Reset and destruction of empty wrappers are safe and idempotent.
    assigned.reset();
    FormatContext empty;
    EXPECT_FALSE(empty);
    empty.reset();
    FormatContext movedEmpty(std::move(empty));
    EXPECT_FALSE(movedEmpty);
}

TEST(FfmpegRaii, FormatContextOpenFailureLeavesWrapperEmpty)
{
    FormatContext context = FormatContext::allocate();
    ASSERT_TRUE(context);

    const int result =
        context.open("keymist-ffmpeg-raii-missing-input-file.mp4");

    EXPECT_LT(result, 0);
    EXPECT_FALSE(context);
    EXPECT_EQ(context.get(), nullptr);

    // Destruction after a failed open must not double-free anything.
    context.reset();
    EXPECT_FALSE(context);
}

TEST(FfmpegRaii, CodecContextOwnsDecoderAllocation)
{
    const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_MPEG4);
    ASSERT_NE(codec, nullptr);

    CodecContext context = CodecContext::allocate(codec);
    ASSERT_TRUE(context);
    ASSERT_NE(context.get(), nullptr);
    EXPECT_EQ(context.get()->codec, codec);

    AVCodecContext *const pointer = context.get();
    CodecContext moved(std::move(context));
    EXPECT_EQ(moved.get(), pointer);
    EXPECT_FALSE(context);

    moved.reset();
    EXPECT_FALSE(moved);
    moved.reset();
}

TEST(FfmpegRaii, DictionarySetsGetsAndMovesEntries)
{
    Dictionary dictionary;
    EXPECT_FALSE(dictionary);
    EXPECT_EQ(dictionary.set("alpha", "one"), 0);
    EXPECT_EQ(dictionary.set("beta", "two"), 0);
    ASSERT_TRUE(dictionary);

    const AVDictionaryEntry *entry =
        av_dict_get(dictionary.get(), "alpha", nullptr, 0);
    ASSERT_NE(entry, nullptr);
    ASSERT_NE(entry->value, nullptr);
    EXPECT_EQ(std::string(entry->value), "one");

    AVDictionary *const pointer = dictionary.get();
    Dictionary moved(std::move(dictionary));
    EXPECT_EQ(moved.get(), pointer);
    EXPECT_FALSE(dictionary);
    EXPECT_EQ(dictionary.get(), nullptr);

    Dictionary assigned;
    assigned = std::move(moved);
    EXPECT_EQ(assigned.get(), pointer);
    EXPECT_FALSE(moved);

    assigned.reset();
    EXPECT_FALSE(assigned);
    assigned.reset();
}

TEST(FfmpegRaii, PacketAndFrameOwnAllocations)
{
    Packet packet = Packet::allocate();
    ASSERT_TRUE(packet);
    ASSERT_NE(packet.get(), nullptr);

    AVPacket *const packetPointer = packet.get();
    Packet movedPacket(std::move(packet));
    EXPECT_EQ(movedPacket.get(), packetPointer);
    EXPECT_FALSE(packet);
    movedPacket.unref();
    movedPacket.reset();
    EXPECT_FALSE(movedPacket);
    movedPacket.unref();
    movedPacket.reset();

    Frame frame = Frame::allocate();
    ASSERT_TRUE(frame);
    ASSERT_NE(frame.get(), nullptr);

    AVFrame *const framePointer = frame.get();
    Frame movedFrame(std::move(frame));
    EXPECT_EQ(movedFrame.get(), framePointer);
    EXPECT_FALSE(frame);
    movedFrame.unref();
    movedFrame.reset();
    EXPECT_FALSE(movedFrame);
    movedFrame.unref();
    movedFrame.reset();
}

TEST(FfmpegRaii, BufferRefOwnsBufferAndExposesData)
{
    BufferRef buffer = BufferRef::allocate(128);
    ASSERT_TRUE(buffer);
    ASSERT_NE(buffer.get(), nullptr);
    EXPECT_EQ(buffer.size(), 128u);
    ASSERT_NE(buffer.data(), nullptr);

    for (std::size_t index = 0; index < buffer.size(); ++index)
    {
        buffer.data()[index] = static_cast<std::uint8_t>(index);
    }

    AVBufferRef *const pointer = buffer.get();
    std::uint8_t *const data = buffer.data();
    BufferRef moved(std::move(buffer));
    EXPECT_EQ(moved.get(), pointer);
    EXPECT_EQ(moved.data(), data);
    EXPECT_EQ(moved.data()[17], 17u);
    EXPECT_FALSE(buffer);
    EXPECT_EQ(buffer.data(), nullptr);
    EXPECT_EQ(buffer.size(), 0u);

    BufferRef assigned;
    assigned = std::move(moved);
    EXPECT_EQ(assigned.get(), pointer);
    EXPECT_FALSE(moved);

    assigned.reset();
    EXPECT_FALSE(assigned);
    EXPECT_EQ(assigned.data(), nullptr);
    assigned.reset();

    BufferRef empty;
    EXPECT_FALSE(empty);
    EXPECT_EQ(empty.size(), 0u);
    EXPECT_EQ(empty.data(), nullptr);
}

} // namespace
} // namespace keymist::media::ffmpeg::detail
