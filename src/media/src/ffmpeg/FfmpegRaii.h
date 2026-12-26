#pragma once

// Internal move-only RAII wrappers for FFmpeg resources.
//
// Every wrapper owns exactly one FFmpeg allocation and releases it through the
// matching FFmpeg cleanup function. Copying is deleted, moving transfers
// ownership and leaves the source empty, and destructors are safe on empty or
// partially initialized values. No FFmpeg type crosses the public media API.

#include <cstddef>
#include <cstdint>
#include <utility>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavcodec/packet.h>
#include <libavformat/avformat.h>
#include <libavutil/buffer.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
}

namespace keymist::media::ffmpeg::detail
{

// Owns an AVFormatContext. Before open it frees with avformat_free_context();
// once opened it closes with avformat_close_input(). avformat_open_input()
// frees the context and sets the pointer to null on failure, so a failed call
// never leaves an owning pointer behind.
class FormatContext final
{
public:
    FormatContext() = default;

    [[nodiscard]] static FormatContext allocate() noexcept
    {
        FormatContext result;
        result.context_ = avformat_alloc_context();
        return result;
    }

    ~FormatContext()
    {
        reset();
    }

    FormatContext(const FormatContext &) = delete;
    FormatContext &operator=(const FormatContext &) = delete;

    FormatContext(FormatContext &&other) noexcept
        : context_(std::exchange(other.context_, nullptr)),
          opened_(std::exchange(other.opened_, false))
    {
    }

    FormatContext &operator=(FormatContext &&other) noexcept
    {
        if (this != &other)
        {
            reset();
            context_ = std::exchange(other.context_, nullptr);
            opened_ = std::exchange(other.opened_, false);
        }
        return *this;
    }

    [[nodiscard]] AVFormatContext *get() const noexcept
    {
        return context_;
    }

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return context_ != nullptr;
    }

    [[nodiscard]] bool isOpen() const noexcept
    {
        return context_ != nullptr && opened_;
    }

    // Calls avformat_open_input() on the owned context. The context must have
    // been allocated and must not already be open. On failure the wrapper is
    // left empty because FFmpeg frees the context itself.
    int open(const char *url, AVDictionary **options = nullptr) noexcept
    {
        if (context_ == nullptr)
        {
            return AVERROR(EINVAL);
        }
        if (opened_)
        {
            return AVERROR(EINVAL);
        }

        const int result =
            avformat_open_input(&context_, url, nullptr, options);

        if (result < 0)
        {
            context_ = nullptr;
            opened_ = false;
        }
        else
        {
            opened_ = true;
        }

        return result;
    }

    // Releases ownership now. Safe to call repeatedly and on an empty wrapper.
    void reset() noexcept
    {
        if (context_ == nullptr)
        {
            opened_ = false;
            return;
        }

        if (opened_)
        {
            avformat_close_input(&context_);
        }
        else
        {
            avformat_free_context(context_);
        }

        context_ = nullptr;
        opened_ = false;
    }

private:
    AVFormatContext *context_ = nullptr;
    bool opened_ = false;
};

// Owns an AVCodecContext. Provided as the clean ownership boundary for any
// codec work that needs it; metadata probing uses codec parameters from the
// demuxer and does not open a decoder.
class CodecContext final
{
public:
    CodecContext() = default;

    explicit CodecContext(AVCodecContext *context) noexcept
        : context_(context)
    {
    }

    [[nodiscard]] static CodecContext allocate(const AVCodec *codec) noexcept
    {
        return CodecContext(avcodec_alloc_context3(codec));
    }

    ~CodecContext()
    {
        reset();
    }

    CodecContext(const CodecContext &) = delete;
    CodecContext &operator=(const CodecContext &) = delete;

    CodecContext(CodecContext &&other) noexcept
        : context_(std::exchange(other.context_, nullptr))
    {
    }

    CodecContext &operator=(CodecContext &&other) noexcept
    {
        if (this != &other)
        {
            reset();
            context_ = std::exchange(other.context_, nullptr);
        }
        return *this;
    }

    [[nodiscard]] AVCodecContext *get() const noexcept
    {
        return context_;
    }

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return context_ != nullptr;
    }

    void reset() noexcept
    {
        if (context_ != nullptr)
        {
            avcodec_free_context(&context_);
            context_ = nullptr;
        }
    }

private:
    AVCodecContext *context_ = nullptr;
};

// Owns an AVDictionary. A dictionary pointer can be handed to FFmpeg through
// out() because that member is the actual owning pointer.
class Dictionary final
{
public:
    Dictionary() = default;

    ~Dictionary()
    {
        reset();
    }

    Dictionary(const Dictionary &) = delete;
    Dictionary &operator=(const Dictionary &) = delete;

    Dictionary(Dictionary &&other) noexcept
        : dictionary_(std::exchange(other.dictionary_, nullptr))
    {
    }

    Dictionary &operator=(Dictionary &&other) noexcept
    {
        if (this != &other)
        {
            reset();
            dictionary_ = std::exchange(other.dictionary_, nullptr);
        }
        return *this;
    }

    [[nodiscard]] AVDictionary *get() const noexcept
    {
        return dictionary_;
    }

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return dictionary_ != nullptr;
    }

    [[nodiscard]] AVDictionary **out() noexcept
    {
        return &dictionary_;
    }

    int set(const char *key, const char *value, int flags = 0) noexcept
    {
        return av_dict_set(&dictionary_, key, value, flags);
    }

    void reset() noexcept
    {
        if (dictionary_ != nullptr)
        {
            av_dict_free(&dictionary_);
            dictionary_ = nullptr;
        }
    }

private:
    AVDictionary *dictionary_ = nullptr;
};

// Owns an AVPacket allocated by av_packet_alloc().
class Packet final
{
public:
    Packet() = default;

    [[nodiscard]] static Packet allocate() noexcept
    {
        return Packet(av_packet_alloc());
    }

    ~Packet()
    {
        reset();
    }

    Packet(const Packet &) = delete;
    Packet &operator=(const Packet &) = delete;

    Packet(Packet &&other) noexcept
        : packet_(std::exchange(other.packet_, nullptr))
    {
    }

    Packet &operator=(Packet &&other) noexcept
    {
        if (this != &other)
        {
            reset();
            packet_ = std::exchange(other.packet_, nullptr);
        }
        return *this;
    }

    [[nodiscard]] AVPacket *get() const noexcept
    {
        return packet_;
    }

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return packet_ != nullptr;
    }

    void unref() noexcept
    {
        if (packet_ != nullptr)
        {
            av_packet_unref(packet_);
        }
    }

    void reset() noexcept
    {
        if (packet_ != nullptr)
        {
            av_packet_free(&packet_);
            packet_ = nullptr;
        }
    }

private:
    explicit Packet(AVPacket *packet) noexcept : packet_(packet)
    {
    }

    AVPacket *packet_ = nullptr;
};

// Owns an AVFrame allocated by av_frame_alloc().
class Frame final
{
public:
    Frame() = default;

    [[nodiscard]] static Frame allocate() noexcept
    {
        return Frame(av_frame_alloc());
    }

    ~Frame()
    {
        reset();
    }

    Frame(const Frame &) = delete;
    Frame &operator=(const Frame &) = delete;

    Frame(Frame &&other) noexcept
        : frame_(std::exchange(other.frame_, nullptr))
    {
    }

    Frame &operator=(Frame &&other) noexcept
    {
        if (this != &other)
        {
            reset();
            frame_ = std::exchange(other.frame_, nullptr);
        }
        return *this;
    }

    [[nodiscard]] AVFrame *get() const noexcept
    {
        return frame_;
    }

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return frame_ != nullptr;
    }

    void unref() noexcept
    {
        if (frame_ != nullptr)
        {
            av_frame_unref(frame_);
        }
    }

    void reset() noexcept
    {
        if (frame_ != nullptr)
        {
            av_frame_free(&frame_);
            frame_ = nullptr;
        }
    }

private:
    explicit Frame(AVFrame *frame) noexcept : frame_(frame)
    {
    }

    AVFrame *frame_ = nullptr;
};

// Owns an AVBufferRef allocated by av_buffer_alloc().
class BufferRef final
{
public:
    BufferRef() = default;

    explicit BufferRef(AVBufferRef *reference) noexcept
        : reference_(reference)
    {
    }

    [[nodiscard]] static BufferRef allocate(std::size_t size) noexcept
    {
        return BufferRef(av_buffer_alloc(size));
    }

    ~BufferRef()
    {
        reset();
    }

    BufferRef(const BufferRef &) = delete;
    BufferRef &operator=(const BufferRef &) = delete;

    BufferRef(BufferRef &&other) noexcept
        : reference_(std::exchange(other.reference_, nullptr))
    {
    }

    BufferRef &operator=(BufferRef &&other) noexcept
    {
        if (this != &other)
        {
            reset();
            reference_ = std::exchange(other.reference_, nullptr);
        }
        return *this;
    }

    [[nodiscard]] AVBufferRef *get() const noexcept
    {
        return reference_;
    }

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return reference_ != nullptr;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return reference_ != nullptr ? reference_->size : 0u;
    }

    [[nodiscard]] std::uint8_t *data() const noexcept
    {
        return reference_ != nullptr ? reference_->data : nullptr;
    }

    void reset() noexcept
    {
        if (reference_ != nullptr)
        {
            av_buffer_unref(&reference_);
            reference_ = nullptr;
        }
    }

private:
    AVBufferRef *reference_ = nullptr;
};

} // namespace keymist::media::ffmpeg::detail
