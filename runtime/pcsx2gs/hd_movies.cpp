// Ours (stop 46): HD movies. Written by Claude (an AI) for the Dirge of Cerberus port; GPL-3.0 like the rest.
//
// The movie player (overlay f68b7a81) draws each decoded picture as one GS point per pixel into a 640x448 buffer that
// holds the picture as its two fields one above the other (even lines in rows 0-223 at FBP 0, odd lines in rows
// 224-447 at FBP 0x46; patch 0002 weaves them at display). Its subtitles and pause screen are drawn over that buffer
// afterwards. This file watches the GIF stream while a movie plays (g_ps2tkMovieId, set by overlay_swap.cpp):
//
//   Saving (PS2TK_HD_MOVIE_DUMP=<folder>): each picture is rebuilt on the CPU from the points and written, with the
//   movie's sound (the SPU2 output, patch 0067), to <folder>\movie_<id>_original.mkv (FFV1, lossless, 640x448 shown
//   4:3, 29.97 pictures/s; 48 kHz PCM). Pictures only: subtitles are drawn later and never saved. From the player's
//   own disc; nothing derived from the game is shipped.
//
//   Playing (default when a file is there; PS2TK_HD_MOVIES=<folder>, default movies_hd next to the exe; =off never):
//   when <folder>\movie_<id>.<mkv|mp4|mov|webm|avi> exists, a thread decodes it and, after the points of native picture
//   k, the GS draws HD picture k over the picture's render target at the upscale (patches/pcsx2gs/0003), before the
//   game draws its subtitles or pause screen over it. The game still decodes and times its own movie, so sound,
//   subtitles, pausing and skipping are the game's own. Without a file nothing changes.
//
//   PS2TK_HD_MOVIE_LOG=1   one line per field of what the stream holds while a movie plays (tests)
#include "dod_pcsx2_gs.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}

extern std::atomic<int> g_ps2tkMovieId;                              // overlay_swap.cpp
extern void (*g_ps2tkPcmTap)(const int16_t *samples, size_t frames); // ps2_audio.cpp (patch 0067)

namespace
{
    // The movie player's picture buffer (stops 41-44).
    constexpr uint32_t kPicW = 640, kPicH = 448, kHalf = kPicH / 2u;
    constexpr uint32_t kPicFbp = 0, kPicFbw = 10;
    constexpr uint32_t kPicPixels = kPicW * kPicH, kHalfPixels = kPicPixels / 2u;

    std::filesystem::path exeDir()
    {
        wchar_t buf[MAX_PATH * 2];
        const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
        return std::filesystem::path(std::wstring(buf, n)).parent_path();
    }

    bool logOn()
    {
        static const bool on = std::getenv("PS2TK_HD_MOVIE_LOG") != nullptr;
        return on;
    }

    // PS2TK_HD_MOVIE_LOG=2 (stop 50): also the order of picture halves (E / O) and subtitle packets (S) in each field,
    // and the first subtitle packets in hex.
    bool log2On()
    {
        static const bool on = []
        {
            const char *v = std::getenv("PS2TK_HD_MOVIE_LOG");
            return v && std::strcmp(v, "2") == 0;
        }();
        return on;
    }
    std::string g_fieldOrder;
    int g_hexDumps = 0;
    uint64_t g_fieldNo = 0; // fields (vsyncs) since start, for the dumps

    // Stop 50: "Save movies as they play" (settings window and Insert menu: PS2TK_SAVE_MOVIES=on, changed live by the
    // menu) saves to movies_original next to the exe. PS2TK_HD_MOVIE_DUMP=<folder> always saves, to that folder.
    std::atomic<bool> g_saveMovies{[]
                                   {
                                       const char *v = std::getenv("PS2TK_SAVE_MOVIES");
                                       return v && (std::strcmp(v, "on") == 0 || std::strcmp(v, "1") == 0);
                                   }()};

    const std::filesystem::path &fixedDumpDir()
    {
        static const std::filesystem::path dir = []
        {
            const char *v = std::getenv("PS2TK_HD_MOVIE_DUMP");
            return (v && *v) ? std::filesystem::path(v) : std::filesystem::path();
        }();
        return dir;
    }

    std::filesystem::path dumpDir()
    {
        if (!fixedDumpDir().empty())
            return fixedDumpDir();
        return g_saveMovies.load() ? exeDir() / "movies_original" : std::filesystem::path();
    }

    // The length of a movie file in seconds (0 = none or unreadable).
    double fileSeconds(const std::filesystem::path &path)
    {
        std::error_code ec;
        if (!std::filesystem::exists(path, ec))
            return 0.0;
        AVFormatContext *fmt = nullptr;
        if (avformat_open_input(&fmt, path.string().c_str(), nullptr, nullptr) < 0)
            return 0.0;
        double s = 0.0;
        if (avformat_find_stream_info(fmt, nullptr) >= 0 && fmt->duration > 0)
            s = fmt->duration / static_cast<double>(AV_TIME_BASE);
        avformat_close_input(&fmt);
        return s;
    }

    const std::filesystem::path &playDir()
    {
        static const std::filesystem::path dir = []
        {
            const char *v = std::getenv("PS2TK_HD_MOVIES");
            if (v && std::strcmp(v, "off") == 0)
                return std::filesystem::path();
            return (v && *v) ? std::filesystem::path(v) : exeDir() / "movies_hd";
        }();
        return dir;
    }

    std::string avError(int err)
    {
        char text[AV_ERROR_MAX_STRING_SIZE] = {};
        av_strerror(err, text, sizeof(text));
        return text;
    }

    // ---- Saving: FFV1 + PCM in Matroska, on a writer thread -------------------------------------------------------

    class Dumper
    {
    public:
        explicit Dumper(const std::filesystem::path &path) : m_path(path)
        {
            m_thread = std::thread([this] { run(); });
        }
        ~Dumper()
        {
            {
                std::lock_guard lock(m_mutex);
                m_stop = true;
            }
            m_cv.notify_one();
            m_thread.join();
        }
        // The movie played to its end (or was skipped): the file gets its real name. Otherwise (the game closed
        // during it) it stays <name>.part, a readable but incomplete file.
        void markComplete()
        {
            std::lock_guard lock(m_mutex);
            m_complete = true;
        }
        // EE thread: one whole picture (RGBA, kPicW x kPicH).
        void picture(const uint32_t *rgba)
        {
            std::vector<uint32_t> copy(rgba, rgba + kPicPixels);
            std::lock_guard lock(m_mutex);
            if (m_pictures.empty() && m_firstPictureSample < 0)
                m_firstPictureSample = m_samplesSeen;
            m_pictures.push_back(std::move(copy));
            m_cv.notify_one();
        }
        // Sound thread: SPU2 output, 48 kHz stereo.
        void sound(const int16_t *samples, size_t frames)
        {
            std::lock_guard lock(m_mutex);
            m_sound.insert(m_sound.end(), samples, samples + frames * 2u);
            m_samplesSeen += static_cast<int64_t>(frames);
            m_cv.notify_one();
        }

    private:
        void run()
        {
            const std::filesystem::path part = std::filesystem::path(m_path).concat(".part");
            const std::string name = part.string();
            if (avformat_alloc_output_context2(&m_fmt, nullptr, "matroska", name.c_str()) < 0 || !m_fmt)
            {
                std::fprintf(stderr, "[hd-movie] cannot write %s\n", name.c_str());
                drainUntilStop();
                return;
            }
            const bool ok = openVideo() && openAudio() && avio_open(&m_fmt->pb, name.c_str(), AVIO_FLAG_WRITE) >= 0 &&
                            avformat_write_header(m_fmt, nullptr) >= 0;
            if (!ok)
            {
                std::fprintf(stderr, "[hd-movie] cannot set up %s\n", name.c_str());
                close(false);
                drainUntilStop();
                return;
            }
            std::fprintf(stderr, "[hd-movie] saving %s\n", name.c_str());
            for (;;)
            {
                std::vector<uint32_t> pic;
                std::vector<int16_t> snd;
                bool stop = false;
                int64_t firstSample = -1;
                {
                    std::unique_lock lock(m_mutex);
                    m_cv.wait(lock, [this] { return m_stop || !m_pictures.empty() || m_sound.size() >= 2048u; });
                    if (!m_pictures.empty())
                    {
                        pic = std::move(m_pictures.front());
                        m_pictures.pop_front();
                    }
                    snd.swap(m_sound);
                    stop = m_stop && m_pictures.empty();
                    firstSample = m_firstPictureSample;
                }
                if (!snd.empty())
                    writeSound(snd);
                if (!pic.empty())
                    writePicture(pic, firstSample);
                if (stop)
                    break;
            }
            close(true);
            bool complete;
            {
                std::lock_guard lock(m_mutex);
                complete = m_complete;
            }
            std::error_code ec;
            // Stop 50: a movie skipped part way through also ends here, so the longer of the saved file and this one
            // is kept: watching a movie to its end later replaces a skipped one, and a skip never shortens a whole one.
            const double had = complete ? fileSeconds(m_path) : 0.0;
            const double now = m_pictureCount * 1001.0 / 30000.0;
            if (complete && had > 0.0 && had + 0.5 >= now)
            {
                std::filesystem::remove(part, ec);
                std::fprintf(stderr, "[hd-movie] kept %s (%.1f s): this play was %.1f s, no longer\n",
                             m_path.string().c_str(), had, now);
                return;
            }
            if (complete)
            {
                std::filesystem::remove(m_path, ec);
                std::filesystem::rename(part, m_path, ec);
            }
            std::fprintf(stderr, "[hd-movie] saved %s: %lld pictures, %.1f s of sound%s\n",
                         (complete && !ec ? m_path : part).string().c_str(), static_cast<long long>(m_pictureCount),
                         m_audioPts / 48000.0, complete ? "" : " (the movie did not finish: incomplete)");
        }

        void drainUntilStop()
        {
            std::unique_lock lock(m_mutex);
            for (;;)
            {
                m_pictures.clear();
                m_sound.clear();
                if (m_stop)
                    return;
                m_cv.wait(lock);
            }
        }

        bool openVideo()
        {
            const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_FFV1);
            if (!codec)
                return false;
            m_vs = avformat_new_stream(m_fmt, nullptr);
            m_venc = avcodec_alloc_context3(codec);
            if (!m_vs || !m_venc)
                return false;
            m_venc->width = kPicW;
            m_venc->height = kPicH;
            m_venc->pix_fmt = AV_PIX_FMT_BGR0;
            m_venc->time_base = AVRational{1001, 30000};
            m_venc->framerate = AVRational{30000, 1001};
            m_venc->sample_aspect_ratio = AVRational{14, 15}; // 640x448 shown 4:3
            m_venc->thread_count = 4;
            av_opt_set_int(m_venc->priv_data, "slices", 16, 0);
            av_opt_set_int(m_venc->priv_data, "slicecrc", 1, 0);
            if (m_fmt->oformat->flags & AVFMT_GLOBALHEADER)
                m_venc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
            if (avcodec_open2(m_venc, codec, nullptr) < 0)
                return false;
            avcodec_parameters_from_context(m_vs->codecpar, m_venc);
            m_vs->time_base = m_venc->time_base;
            m_vs->sample_aspect_ratio = m_venc->sample_aspect_ratio;
            m_vframe = av_frame_alloc();
            m_vframe->format = m_venc->pix_fmt;
            m_vframe->width = kPicW;
            m_vframe->height = kPicH;
            return av_frame_get_buffer(m_vframe, 0) >= 0;
        }

        bool openAudio()
        {
            const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_PCM_S16LE);
            if (!codec)
                return false;
            m_as = avformat_new_stream(m_fmt, nullptr);
            m_aenc = avcodec_alloc_context3(codec);
            if (!m_as || !m_aenc)
                return false;
            m_aenc->sample_fmt = AV_SAMPLE_FMT_S16;
            m_aenc->sample_rate = 48000;
            av_channel_layout_default(&m_aenc->ch_layout, 2);
            m_aenc->time_base = AVRational{1, 48000};
            if (m_fmt->oformat->flags & AVFMT_GLOBALHEADER)
                m_aenc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
            if (avcodec_open2(m_aenc, codec, nullptr) < 0)
                return false;
            avcodec_parameters_from_context(m_as->codecpar, m_aenc);
            m_as->time_base = m_aenc->time_base;
            return true;
        }

        void drain(AVCodecContext *enc, AVStream *st)
        {
            AVPacket *pkt = av_packet_alloc();
            while (avcodec_receive_packet(enc, pkt) >= 0)
            {
                av_packet_rescale_ts(pkt, enc->time_base, st->time_base);
                pkt->stream_index = st->index;
                av_interleaved_write_frame(m_fmt, pkt);
            }
            av_packet_free(&pkt);
        }

        void writePicture(const std::vector<uint32_t> &pic, int64_t firstSample)
        {
            if (av_frame_make_writable(m_vframe) < 0)
                return;
            for (uint32_t y = 0; y < kPicH; ++y)
            {
                uint8_t *dst = m_vframe->data[0] + static_cast<size_t>(y) * m_vframe->linesize[0];
                const uint32_t *src = pic.data() + static_cast<size_t>(y) * kPicW;
                for (uint32_t x = 0; x < kPicW; ++x)
                {
                    const uint32_t c = src[x]; // bytes R G B A
                    dst[4 * x + 0] = static_cast<uint8_t>(c >> 16);
                    dst[4 * x + 1] = static_cast<uint8_t>(c >> 8);
                    dst[4 * x + 2] = static_cast<uint8_t>(c);
                    dst[4 * x + 3] = 0;
                }
            }
            // Picture 0 sits where the sound was when it arrived, so the file plays in sync; the rest follow at 29.97.
            const int64_t start = firstSample > 0 ? (firstSample * 30000 + 24000 * 1001) / (48000 * 1001) : 0;
            m_vframe->pts = start + m_pictureCount++;
            if (avcodec_send_frame(m_venc, m_vframe) >= 0)
                drain(m_venc, m_vs);
        }

        void writeSound(const std::vector<int16_t> &snd)
        {
            const size_t frames = snd.size() / 2u;
            AVFrame *f = av_frame_alloc();
            f->format = AV_SAMPLE_FMT_S16;
            f->sample_rate = 48000;
            av_channel_layout_default(&f->ch_layout, 2);
            f->nb_samples = static_cast<int>(frames);
            if (av_frame_get_buffer(f, 0) >= 0)
            {
                std::memcpy(f->data[0], snd.data(), frames * 4u);
                f->pts = m_audioPts;
                m_audioPts += static_cast<int64_t>(frames);
                if (avcodec_send_frame(m_aenc, f) >= 0)
                    drain(m_aenc, m_as);
            }
            av_frame_free(&f);
        }

        void close(bool finish)
        {
            if (finish)
            {
                if (m_venc && avcodec_send_frame(m_venc, nullptr) >= 0)
                    drain(m_venc, m_vs);
                if (m_aenc && avcodec_send_frame(m_aenc, nullptr) >= 0)
                    drain(m_aenc, m_as);
                av_write_trailer(m_fmt);
            }
            if (m_fmt && m_fmt->pb)
                avio_closep(&m_fmt->pb);
            av_frame_free(&m_vframe);
            avcodec_free_context(&m_venc);
            avcodec_free_context(&m_aenc);
            avformat_free_context(m_fmt);
            m_fmt = nullptr;
        }

        std::filesystem::path m_path;
        std::thread m_thread;
        std::mutex m_mutex;
        std::condition_variable m_cv;
        std::deque<std::vector<uint32_t>> m_pictures;
        std::vector<int16_t> m_sound;
        int64_t m_samplesSeen = 0, m_firstPictureSample = -1;
        bool m_stop = false, m_complete = false;
        AVFormatContext *m_fmt = nullptr;
        AVStream *m_vs = nullptr, *m_as = nullptr;
        AVCodecContext *m_venc = nullptr, *m_aenc = nullptr;
        AVFrame *m_vframe = nullptr;
        int64_t m_pictureCount = 0, m_audioPts = 0;
    };

    std::mutex g_dumperMutex; // the sound tap runs on another thread
    std::unique_ptr<Dumper> g_dumper;

    void pcmTap(const int16_t *samples, size_t frames)
    {
        std::lock_guard lock(g_dumperMutex);
        if (g_dumper)
            g_dumper->sound(samples, frames);
    }

    // ---- Playing: decode the player's HD file on a thread ----------------------------------------------------------

    struct HdFrame
    {
        std::vector<uint8_t> rgba;
        uint32_t width = 0, height = 0;
        int64_t index = -1;
        struct Player *owner = nullptr;
    };

    struct Player
    {
        static constexpr int kSlots = 6;
        std::filesystem::path path;
        std::thread thread;
        std::mutex mutex;
        std::condition_variable cv;
        HdFrame slots[kSlots];
        bool busy[kSlots] = {}; // decoded and waiting, or with the GS
        std::deque<int> ready;  // decoded, in order
        std::atomic<int> withGs{0};
        bool stop = false, ended = false;
        uint32_t maxW = 0, maxH = 0;
        int64_t decoded = 0, shown = 0, missed = 0;

        ~Player()
        {
            {
                std::lock_guard lock(mutex);
                stop = true;
            }
            cv.notify_all();
            if (thread.joinable())
                thread.join();
        }

        void run()
        {
            const std::string name = path.string();
            AVFormatContext *fmt = nullptr;
            AVCodecContext *dec = nullptr;
            SwsContext *sws = nullptr;
            AVPacket *pkt = av_packet_alloc();
            AVFrame *frame = av_frame_alloc();
            int vidx = -1;
            int err = avformat_open_input(&fmt, name.c_str(), nullptr, nullptr);
            if (err >= 0)
                err = avformat_find_stream_info(fmt, nullptr);
            if (err >= 0)
            {
                const AVCodec *codec = nullptr;
                vidx = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
                if (vidx >= 0 && codec && (dec = avcodec_alloc_context3(codec)) != nullptr)
                {
                    avcodec_parameters_to_context(dec, fmt->streams[vidx]->codecpar);
                    dec->thread_count = 0;
                    err = avcodec_open2(dec, codec, nullptr);
                }
                else
                    err = AVERROR_DECODER_NOT_FOUND;
            }
            if (err < 0)
                std::fprintf(stderr, "[hd-movie] cannot play %s: %s\n", name.c_str(), avError(err).c_str());
            else
            {
                // Never larger than the picture's render target at the upscale (more would be thrown away there).
                uint32_t w = static_cast<uint32_t>(dec->width), h = static_cast<uint32_t>(dec->height);
                if (w > maxW || h > maxH)
                {
                    const double s = std::min(double(maxW) / w, double(maxH) / h);
                    w = std::max(2u, static_cast<uint32_t>(w * s) & ~1u);
                    h = std::max(2u, static_cast<uint32_t>(h * s) & ~1u);
                }
                std::fprintf(stderr, "[hd-movie] playing %s (%dx%d, shown at %ux%u)\n", name.c_str(), dec->width, dec->height,
                             w, h);
                bool flushing = false;
                for (;;)
                {
                    int got = avcodec_receive_frame(dec, frame);
                    if (got == AVERROR(EAGAIN) && !flushing)
                    {
                        const int r = av_read_frame(fmt, pkt);
                        if (r < 0)
                        {
                            flushing = true;
                            avcodec_send_packet(dec, nullptr);
                        }
                        else
                        {
                            if (pkt->stream_index == vidx)
                                avcodec_send_packet(dec, pkt);
                            av_packet_unref(pkt);
                        }
                        continue;
                    }
                    if (got < 0)
                        break; // end of file or error
                    // A free slot (the GS may still hold some).
                    int slot = -1;
                    {
                        std::unique_lock lock(mutex);
                        cv.wait(lock, [&] {
                            if (stop)
                                return true;
                            for (int i = 0; i < kSlots; ++i)
                                if (!busy[i])
                                {
                                    slot = i;
                                    return true;
                                }
                            return false;
                        });
                        if (stop)
                            break;
                    }
                    HdFrame &f = slots[slot];
                    sws = sws_getCachedContext(sws, frame->width, frame->height, static_cast<AVPixelFormat>(frame->format),
                                               static_cast<int>(w), static_cast<int>(h), AV_PIX_FMT_RGBA, SWS_BICUBIC,
                                               nullptr, nullptr, nullptr);
                    f.rgba.resize(static_cast<size_t>(w) * h * 4u);
                    uint8_t *dst[4] = {f.rgba.data(), nullptr, nullptr, nullptr};
                    int stride[4] = {static_cast<int>(w * 4u), 0, 0, 0};
                    if (sws)
                        sws_scale(sws, frame->data, frame->linesize, 0, frame->height, dst, stride);
                    for (size_t i = 3; i < f.rgba.size(); i += 4)
                        f.rgba[i] = 0x80; // the GS's full alpha
                    f.width = w;
                    f.height = h;
                    f.owner = this;
                    {
                        std::lock_guard lock(mutex);
                        f.index = decoded++;
                        busy[slot] = true;
                        ready.push_back(slot);
                    }
                    cv.notify_all();
                    av_frame_unref(frame);
                }
            }
            {
                std::lock_guard lock(mutex);
                ended = true;
            }
            cv.notify_all();
            sws_freeContext(sws);
            av_frame_free(&frame);
            av_packet_free(&pkt);
            avcodec_free_context(&dec);
            avformat_close_input(&fmt);
        }

        // EE thread: HD picture `index`, or null when it is not there in time (the native picture stays).
        HdFrame *take(int64_t index)
        {
            std::unique_lock lock(mutex);
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(40);
            for (;;)
            {
                while (!ready.empty() && slots[ready.front()].index < index)
                {
                    busy[ready.front()] = false; // the game skipped ahead: drop
                    ready.pop_front();
                    cv.notify_all();
                }
                if (!ready.empty())
                {
                    if (slots[ready.front()].index != index)
                        return nullptr; // the file is ahead (should not happen)
                    const int slot = ready.front();
                    ready.pop_front();
                    return &slots[slot];
                }
                if (ended || cv.wait_until(lock, deadline) == std::cv_status::timeout)
                    return ready.empty() || slots[ready.front()].index != index ? nullptr : take(lock);
            }
        }

        HdFrame *take(std::unique_lock<std::mutex> &)
        {
            const int slot = ready.front();
            ready.pop_front();
            return &slots[slot];
        }

        void release(HdFrame *f)
        {
            {
                std::lock_guard lock(mutex);
                busy[f - slots] = false;
            }
            cv.notify_all();
        }
    };

    void frameDone(void *user)
    {
        HdFrame *f = static_cast<HdFrame *>(user);
        Player *p = f->owner;
        p->release(f);
        p->withGs.fetch_sub(1);
    }

    std::unique_ptr<Player> g_player;
    std::vector<std::unique_ptr<Player>> g_retired; // ended, but the GS may still hold frames

    std::filesystem::path findHdFile(int id)
    {
        const std::filesystem::path &dir = playDir();
        if (dir.empty())
            return {};
        char stem[32];
        std::snprintf(stem, sizeof(stem), "movie_%02d", id);
        for (const char *ext : {".mkv", ".mp4", ".mov", ".webm", ".avi"})
        {
            std::error_code ec;
            const std::filesystem::path p = dir / (std::string(stem) + ext);
            if (std::filesystem::is_regular_file(p, ec))
                return p;
        }
        return {};
    }

    int gsScale()
    {
        const char *v = std::getenv("PS2TK_GS_SCALE");
        const int n = v ? std::atoi(v) : 4;
        return n < 1 ? 1 : (n > 8 ? 8 : n);
    }

    // ---- The GIF stream ---------------------------------------------------------------------------------------------

    struct GifParser
    {
        uint32_t left = 0; // qwords (PACKED, IMAGE) or 64-bit words (REGLIST) still to come in this tag
        uint32_t flg = 0, nreg = 0, reg = 0;
        uint64_t regs = 0;
    };

    struct Stats
    {
        uint64_t tags[4] = {}, points = 0, otherPrims = 0, imageQw = 0, ad = 0, halves = 0, afterPicture = 0;
        int minX = 1 << 30, maxX = -1, minY = 1 << 30, maxY = -1;
        uint64_t frameReg[2] = {}, xyoffReg[2] = {};
        // Everything else (subtitles, pause screen): last PRIM / FRAME / XYOFFSET, buffer rows, vertices per half.
        uint64_t oPrim = 0, oFrame = 0, oXyoff = 0, oTop = 0, oBottom = 0;
        int oMinY = 1 << 30, oMaxY = -1, oMinX = 1 << 30, oMaxX = -1;
    };

    // ---- Subtitles in both halves (stop 50) ----------------------------------------------------------------------
    // In each field the movie player draws one half of a picture (even lines, then odd lines the next field) and then
    // its subtitle layer (sprites, GS context 2), but into the OTHER half: the one the TV shows this field. On a PS2
    // that is right. Woven whole (patch 0002), the half just drawn has no text yet, so every other line of the
    // letters was missing (the stripes). Now each half keeps the game's own subtitle packets for it, and when a half
    // gets its new picture they are drawn into it again (ps2tkHdMovieGifBefore). The two halves' packets differ in Y
    // AND in the font rows they read (V), so moving one half's packet into the other (first tries: Y only, then Y+V)
    // left rows missing from the letters. An HD picture covers both halves on the even field, so then both get text.
    // Fields without a picture (the pause screen) are left alone. PS2TK_MOVIE_SUBS=off: as before.
    uint32_t g_subsHalves = 0;      // halves drawn this field: 1 even, 2 odd (both with an HD picture)
    uint32_t g_subsPointsHalf = 0;  // the half the game's points went to this field (1 / 2)
    uint64_t g_subsMoved = 0, g_subsFields = 0;
    struct SubsPacket
    {
        int path;
        std::vector<uint8_t> bytes;
    };
    std::vector<SubsPacket> g_subsCache[3];        // [1] even half, [2] odd half: the game's last packets for it
    uint64_t g_subsCacheField[3] = {}, g_subsReplayField[3] = {};

    bool subsFixOn()
    {
        static const bool on = []
        {
            // On by default (stop 50, playtester: "letters complete"); PS2TK_MOVIE_SUBS=off turns it off.
            const char *v = std::getenv("PS2TK_MOVIE_SUBS");
            return !(v && std::strcmp(v, "off") == 0);
        }();
        return on;
    }

    GifParser g_parser[4];
    Stats g_stats;
    uint64_t g_prim = 0, g_xyoffset[2] = {}, g_frame[2] = {};
    uint32_t g_rgba = 0;
    int g_lastId = -1;
    uint64_t g_calls = 0;
    bool g_pictureDoneInCall = false;

    std::vector<uint32_t> g_picture; // rebuilt picture (progressive), saving only
    uint32_t g_halfPoints[2] = {};   // points so far in the even / odd lines' half
    std::vector<uint32_t> g_halvesDone; // 1 even, 2 odd: finished in the packet being parsed
    int64_t g_pictureIndex = 0;      // pictures finished (both halves) since the movie started
    HdFrame *g_heldFrame = nullptr;  // HD picture whose even half is drawn, odd half still to come

    void vertex(uint32_t x16, uint32_t y16)
    {
        if ((g_prim & 7u) != 0u)
        {
            ++g_stats.otherPrims;
            if (g_pictureDoneInCall)
                ++g_stats.afterPicture;
            const int c = static_cast<int>((g_prim >> 9) & 1u);
            const uint64_t fr = g_frame[c];
            const int fw = static_cast<int>((fr >> 16) & 0x3Fu), fp = static_cast<int>(fr & 0x1FFu);
            const int ox = static_cast<int>(g_xyoffset[c] & 0xFFFFu), oy = static_cast<int>((g_xyoffset[c] >> 32) & 0xFFFFu);
            const int vx = (static_cast<int>(x16) - ox) >> 4;
            const int vy = ((static_cast<int>(y16) - oy) >> 4) + (fw ? (fp / fw) * 32 : 0);
            g_stats.oPrim = g_prim;
            g_stats.oFrame = fr;
            g_stats.oXyoff = g_xyoffset[c];
            g_stats.oMinY = std::min(g_stats.oMinY, vy);
            g_stats.oMaxY = std::max(g_stats.oMaxY, vy);
            g_stats.oMinX = std::min(g_stats.oMinX, vx);
            g_stats.oMaxX = std::max(g_stats.oMaxX, vx);
            ++(vy < static_cast<int>(kHalf) ? g_stats.oTop : g_stats.oBottom);
            return;
        }
        const int ctxt = static_cast<int>((g_prim >> 9) & 1u);
        const uint64_t frame = g_frame[ctxt];
        const int ofx = static_cast<int>(g_xyoffset[ctxt] & 0xFFFFu), ofy = static_cast<int>((g_xyoffset[ctxt] >> 32) & 0xFFFFu);
        const int x = (static_cast<int>(x16) - ofx) >> 4;
        const int fbw = static_cast<int>((frame >> 16) & 0x3Fu), fbp = static_cast<int>(frame & 0x1FFu);
        // Rows of the picture buffer: a FRAME lower in the buffer (FBP 0x46) starts that many page rows down.
        const int y = ((static_cast<int>(y16) - ofy) >> 4) + (fbw ? (fbp / fbw) * 32 : 0);
        ++g_stats.points;
        g_stats.minX = std::min(g_stats.minX, x);
        g_stats.maxX = std::max(g_stats.maxX, x);
        g_stats.minY = std::min(g_stats.minY, y);
        g_stats.maxY = std::max(g_stats.maxY, y);
        g_stats.frameReg[ctxt] = frame;
        g_stats.xyoffReg[ctxt] = g_xyoffset[ctxt];
        if (fbw != static_cast<int>(kPicFbw) || x < 0 || y < 0 || x >= static_cast<int>(kPicW) || y >= static_cast<int>(kPicH))
            return;
        if (!g_picture.empty())
        {
            const uint32_t line = y < static_cast<int>(kHalf) ? 2u * y : 2u * (y - kHalf) + 1u;
            g_picture[line * kPicW + x] = g_rgba;
        }
        // The game draws the even lines' half (rows 0-223) in one field and the odd lines' half in the next.
        const int half = y < static_cast<int>(kHalf) ? 0 : 1;
        if (++g_halfPoints[half] >= kHalfPixels)
        {
            g_halfPoints[half] = 0;
            g_pictureDoneInCall = true;
            ++g_stats.halves;
            g_halvesDone.push_back(1u << half);
        }
    }

    void setRgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
    {
        g_rgba = (r & 0xFFu) | ((g & 0xFFu) << 8) | ((b & 0xFFu) << 16) | ((a & 0xFFu) << 24);
    }

    void adWrite(uint32_t addr, uint64_t data)
    {
        ++g_stats.ad;
        switch (addr)
        {
        case 0x00: g_prim = data; break;
        case 0x01: g_rgba = static_cast<uint32_t>(data); break;
        case 0x18: g_xyoffset[0] = data; break;
        case 0x19: g_xyoffset[1] = data; break;
        case 0x4C: g_frame[0] = data; break;
        case 0x4D: g_frame[1] = data; break;
        case 0x05: case 0x04: case 0x0C: case 0x0D:
            vertex(static_cast<uint32_t>(data & 0xFFFFu), static_cast<uint32_t>((data >> 16) & 0xFFFFu));
            break;
        default: break;
        }
    }

    void packedReg(uint32_t r, const uint8_t *q)
    {
        uint64_t lo, hi;
        std::memcpy(&lo, q, 8);
        std::memcpy(&hi, q + 8, 8);
        switch (r)
        {
        case 0x0: g_prim = lo & 0x7FFu; break;
        case 0x1: setRgba(static_cast<uint32_t>(lo), static_cast<uint32_t>(lo >> 32), static_cast<uint32_t>(hi),
                          static_cast<uint32_t>(hi >> 32)); break;
        case 0x4: case 0x5: case 0xC: case 0xD:
            vertex(static_cast<uint32_t>(lo & 0xFFFFu), static_cast<uint32_t>((lo >> 32) & 0xFFFFu));
            break;
        case 0xE: adWrite(static_cast<uint32_t>(hi & 0xFFu), lo); break;
        default: break;
        }
    }

    void reglistReg(uint32_t r, uint64_t v)
    {
        switch (r)
        {
        case 0x0: g_prim = v & 0x7FFu; break;
        case 0x1: g_rgba = static_cast<uint32_t>(v); break;
        case 0x4: case 0x5: case 0xC: case 0xD:
            vertex(static_cast<uint32_t>(v & 0xFFFFu), static_cast<uint32_t>((v >> 16) & 0xFFFFu));
            break;
        default: break;
        }
    }

    void parse(GifParser &p, const uint8_t *data, uint32_t size)
    {
        uint32_t pos = 0;
        while (pos + 16u <= size)
        {
            const uint8_t *q = data + pos;
            if (p.left == 0u)
            {
                uint64_t lo, hi;
                std::memcpy(&lo, q, 8);
                std::memcpy(&hi, q + 8, 8);
                const uint32_t nloop = static_cast<uint32_t>(lo & 0x7FFFu);
                p.flg = static_cast<uint32_t>((lo >> 58) & 3u);
                p.nreg = static_cast<uint32_t>((lo >> 60) & 0xFu);
                if (p.nreg == 0u)
                    p.nreg = 16u;
                p.regs = hi;
                p.reg = 0;
                ++g_stats.tags[p.flg];
                if ((lo >> 46) & 1u)
                    g_prim = (lo >> 47) & 0x7FFu;
                p.left = p.flg <= 1u ? nloop * p.nreg : nloop;
                pos += 16u;
                continue;
            }
            if (p.flg == 0u)
            {
                packedReg(static_cast<uint32_t>((p.regs >> (4u * p.reg)) & 0xFu), q);
                p.reg = (p.reg + 1u) % p.nreg;
                --p.left;
                pos += 16u;
            }
            else if (p.flg == 1u)
            {
                for (int w = 0; w < 2 && p.left != 0u; ++w)
                {
                    uint64_t v;
                    std::memcpy(&v, q + 8 * w, 8);
                    reglistReg(static_cast<uint32_t>((p.regs >> (4u * p.reg)) & 0xFu), v);
                    p.reg = (p.reg + 1u) % p.nreg;
                    --p.left;
                }
                pos += 16u; // an odd count leaves the second word as padding
            }
            else
            {
                const uint32_t qw = std::min<uint32_t>(p.left, (size - pos) / 16u);
                g_stats.imageQw += qw;
                p.left -= qw;
                pos += qw * 16u;
            }
        }
    }

    void flushLog(int id)
    {
        const Stats &s = g_stats;
        if (s.points || s.otherPrims || s.imageQw)
            std::fprintf(stderr,
                         "[hd-movie] id %d calls %llu tags P/R/I %llu/%llu/%llu points %llu x %d..%d y %d..%d halves %llu "
                         "(other prims after one in the same packet %llu) other %llu image-qw %llu a+d %llu frame1 %llx frame2 %llx "
                         "xyoff1 %llx xyoff2 %llx\n",
                         id, static_cast<unsigned long long>(g_calls), static_cast<unsigned long long>(s.tags[0]),
                         static_cast<unsigned long long>(s.tags[1]), static_cast<unsigned long long>(s.tags[2] + s.tags[3]),
                         static_cast<unsigned long long>(s.points), s.minX, s.maxX, s.minY, s.maxY,
                         static_cast<unsigned long long>(s.halves), static_cast<unsigned long long>(s.afterPicture),
                         static_cast<unsigned long long>(s.otherPrims), static_cast<unsigned long long>(s.imageQw),
                         static_cast<unsigned long long>(s.ad), static_cast<unsigned long long>(s.frameReg[0]),
                         static_cast<unsigned long long>(s.frameReg[1]), static_cast<unsigned long long>(s.xyoffReg[0]),
                         static_cast<unsigned long long>(s.xyoffReg[1]));
        if (s.otherPrims)
            std::fprintf(stderr, "[hd-movie] id %d overlay prim %llx frame %llx xyoff %llx x %d..%d rows %d..%d vertices top/bottom half %llu/%llu\n",
                         id, static_cast<unsigned long long>(s.oPrim), static_cast<unsigned long long>(s.oFrame),
                         static_cast<unsigned long long>(s.oXyoff), s.oMinX, s.oMaxX, s.oMinY, s.oMaxY,
                         static_cast<unsigned long long>(s.oTop), static_cast<unsigned long long>(s.oBottom));
        if (!g_fieldOrder.empty())
            std::fprintf(stderr, "[hd-movie] id %d order %s\n", id, g_fieldOrder.c_str());
        g_fieldOrder.clear();
        g_stats = Stats{};
        g_calls = 0;
    }

    void movieStarted(int id)
    {
        for (GifParser &p : g_parser)
            p = GifParser{};
        g_halfPoints[0] = g_halfPoints[1] = 0;
        g_halvesDone.clear();
        g_pictureIndex = 0;
        g_heldFrame = nullptr;
        if (!dumpDir().empty())
        {
            std::error_code ec;
            std::filesystem::create_directories(dumpDir(), ec);
            char name[48];
            std::snprintf(name, sizeof(name), "movie_%02d_original.mkv", id);
            g_picture.assign(kPicPixels, 0u);
            std::lock_guard lock(g_dumperMutex);
            g_dumper = std::make_unique<Dumper>(dumpDir() / name);
            g_ps2tkPcmTap = pcmTap;
        }
        const std::filesystem::path hd = findHdFile(id);
        if (!hd.empty())
        {
            if (!dodpcsx2::hdMovieSupported())
                std::fprintf(stderr, "[hd-movie] %s is there, but this pcsx2gs.dll cannot show it (patches/pcsx2gs/0003)\n",
                             hd.string().c_str());
            else
            {
                g_player = std::make_unique<Player>();
                g_player->path = hd;
                g_player->maxW = kPicW * static_cast<uint32_t>(gsScale());
                g_player->maxH = kPicH * static_cast<uint32_t>(gsScale());
                Player *p = g_player.get();
                g_player->thread = std::thread([p] { p->run(); });
            }
        }
        std::fprintf(stderr, "[hd-movie] movie %d: %s%s\n", id, g_player ? "HD file" : "no HD file",
                     g_dumper ? ", saving it" : "");
    }

    void movieEnded(int id)
    {
        if (g_subsMoved)
            std::fprintf(stderr, "[hd-movie] movie %d: subtitle packets drawn into the half just drawn: %llu (%llu fields)\n", id,
                         static_cast<unsigned long long>(g_subsMoved), static_cast<unsigned long long>(g_subsFields));
        g_subsMoved = g_subsFields = 0;
        if (g_dumper)
        {
            std::unique_ptr<Dumper> d;
            {
                std::lock_guard lock(g_dumperMutex);
                d = std::move(g_dumper);
            }
            g_picture.clear();
            d->markComplete();
            d.reset(); // finishes the file on its thread
        }
        if (g_player)
        {
            if (g_heldFrame)
            {
                g_player->release(g_heldFrame);
                g_heldFrame = nullptr;
            }
            std::fprintf(stderr, "[hd-movie] movie %d ended: %lld native pictures, %lld HD shown, %lld without an HD picture in time\n",
                         id, static_cast<long long>(g_pictureIndex), static_cast<long long>(g_player->shown),
                         static_cast<long long>(g_player->missed));
            dodpcsx2::hdMovieFrame(dodpcsx2::HdMovieFrame{nullptr, 0, 0, 0, 0, 0, 0, nullptr, nullptr}); // free the texture
            g_retired.push_back(std::move(g_player));
        }
        // Players whose frames the GS has all given back can go.
        g_retired.erase(std::remove_if(g_retired.begin(), g_retired.end(), [](const std::unique_ptr<Player> &p) { return p->withGs.load() == 0; }),
                        g_retired.end());
    }

    void halfGone(void *user) // the GS drew the first half's picture; the frame stays held for the odd half
    {
        static_cast<HdFrame *>(user)->owner->withGs.fetch_sub(1);
    }

    void sendHalf(HdFrame *f, uint32_t which, bool last)
    {
        f->owner->withGs.fetch_add(1);
        dodpcsx2::hdMovieFrame(dodpcsx2::HdMovieFrame{f->rgba.data(), f->width, f->height, kPicFbp, kPicFbw, kPicH, which,
                                                      last ? frameDone : halfGone, f});
    }

    // One half of picture g_pictureIndex is in the GS's queue: the HD picture's same half goes right after it.
    void halfDone(uint32_t which)
    {
        const int64_t index = g_pictureIndex;
        // The original movie (no HD file): on the field after the even half the GS shows the last whole picture
        // again, so two pictures are never woven together (PS2TK_MOVIE_WHOLE=off: as before).
        static const bool whole = []
        {
            const char *v = std::getenv("PS2TK_MOVIE_WHOLE");
            return !(v && std::strcmp(v, "off") == 0);
        }();
        if (!g_player && whole)
            dodpcsx2::movieHalf(which);
        g_subsHalves |= which;
        g_subsPointsHalf = which;
        if (which == 1u)
        {
            if (g_player && g_heldFrame) // two even halves in a row: let the old one go
            {
                g_player->release(g_heldFrame);
                g_heldFrame = nullptr;
            }
            if (g_player)
            {
                // The whole HD picture at once: the odd lines still on screen belong to the previous picture, and
                // weaving them with this one's even lines would comb anything that moves. The game's own odd half
                // comes next field and is covered again below.
                g_heldFrame = g_player->take(index);
                if (g_heldFrame)
                {
                    sendHalf(g_heldFrame, 3u, false);
                    g_subsHalves |= 2u; // the HD picture covered the odd half's subtitle too
                }
            }
            return;
        }
        // The odd half finishes the picture.
        ++g_pictureIndex;
        if (g_dumper && !g_picture.empty())
            g_dumper->picture(g_picture.data());
        if (!g_player)
            return;
        HdFrame *f = g_heldFrame ? g_heldFrame : g_player->take(index);
        g_heldFrame = nullptr;
        if (!f)
        {
            ++g_player->missed;
            return;
        }
        ++g_player->shown;
        sendHalf(f, 2u, true);
    }
}

// Called for every packet handed to PCSX2's GS (pcsx2gs_glue.cpp countedGif), on the game thread, after the packet
// went to the GS queue: an HD picture queued here lands right after the points it replaces.
// Stop 50: called for every packet BEFORE it goes to PCSX2's GS (pcsx2gs_glue.cpp countedGif). True = this file
// handled it (a subtitle packet: kept for its half, drawn where a picture was drawn this field); false = the caller
// sends it as it is.
bool ps2tkHdMovieGifBefore(int path, const uint8_t *data, uint32_t size)
{
    if (path < 1 || path > 3 || g_lastId < 0 || !subsFixOn() || g_subsHalves == 0u || g_subsPointsHalf == 0u)
        return false;
    if (g_ps2tkMovieId.load(std::memory_order_relaxed) != g_lastId || g_parser[path].left != 0u || (size % 16u) != 0u)
        return false;
    // Is it a subtitle packet: sprites (or other non-point shapes) in context 2 drawn into the picture buffer? Only
    // whole PACKED / REGLIST tags are read. The Y of each of its vertices is noted (byte offset of the 64-bit word,
    // first bit of the 16-bit Y), to be moved.
    struct YField
    {
        uint32_t at, bit;
        bool textured;
    };
    std::vector<YField> ys;
    uint64_t prim = g_prim, frame2 = g_frame[1];
    bool subtitle = false, other = false;
    uint32_t pos = 0;
    while (pos + 16u <= size)
    {
        uint64_t lo, hi;
        std::memcpy(&lo, data + pos, 8);
        std::memcpy(&hi, data + pos + 8, 8);
        const uint32_t nloop = static_cast<uint32_t>(lo & 0x7FFFu);
        const uint32_t flg = static_cast<uint32_t>((lo >> 58) & 3u);
        uint32_t nreg = static_cast<uint32_t>((lo >> 60) & 0xFu);
        if (nreg == 0u)
            nreg = 16u;
        if ((lo >> 46) & 1u)
            prim = (lo >> 47) & 0x7FFu;
        pos += 16u;
        if (flg >= 2u) // IMAGE: not a subtitle packet
            return false;
        const uint32_t words = nloop * nreg;
        auto vertexReg = [](uint32_t r) { return r == 0x4u || r == 0x5u || r == 0xCu || r == 0xDu; };
        auto onVertex = [&](uint32_t at, uint32_t bit)
        {
            const bool ctx2 = ((prim >> 9) & 1u) != 0u;
            if ((prim & 7u) != 0u && ctx2 && (frame2 & 0x1FFu) == kPicFbp && ((frame2 >> 16) & 0x3Fu) == kPicFbw)
            {
                subtitle = true;
                ys.push_back(YField{at, bit, ((prim >> 4) & 1u) != 0u});
            }
            else
                other = true;
        };
        for (uint32_t i = 0; i < words; ++i)
        {
            const uint32_t r = static_cast<uint32_t>((hi >> (4u * (i % nreg))) & 0xFu);
            if (flg == 0u)
            {
                if (pos + 16u > size)
                    return false;
                uint64_t dlo, dhi;
                std::memcpy(&dlo, data + pos, 8);
                std::memcpy(&dhi, data + pos + 8, 8);
                if (r == 0x0u)
                    prim = dlo & 0x7FFu;
                else if (vertexReg(r))
                    onVertex(pos, 32u); // PACKED XYZ: Y in bits 32-47
                else if (r == 0xEu)
                {
                    const uint32_t a = static_cast<uint32_t>(dhi & 0xFFu);
                    if (a == 0x00u)
                        prim = dlo & 0x7FFu;
                    else if (a == 0x4Du)
                        frame2 = dlo;
                    else if (a == 0x19u || a == 0x41u)
                        other = true; // the player never sets XYOFFSET_2 / SCISSOR_2 here; leave such a packet alone
                    else if (vertexReg(a))
                        onVertex(pos, 16u); // A+D XYZ: Y in bits 16-31
                }
                pos += 16u;
            }
            else
            {
                const uint32_t at = pos + 8u * (i & 1u);
                if (at + 8u > size)
                    return false;
                if (r == 0x0u)
                {
                    uint64_t v;
                    std::memcpy(&v, data + at, 8);
                    prim = v & 0x7FFu;
                }
                else if (vertexReg(r))
                    onVertex(at, 16u); // REGLIST XYZ: Y in bits 16-31
                if ((i & 1u) || i + 1u == words)
                    pos += 16u;
            }
        }
    }
    if (!subtitle || other)
        return false;

    // The game drew into the half it shows this field: the other one from this field's points.
    const uint32_t gameHalf = g_subsPointsHalf == 1u ? 2u : 1u;
    // Each half keeps the game's own packets for it (the player draws the font at half height, every other texel
    // row per half: the two halves' packets differ in Y and in V, prologue dump PS2TK_HD_MOVIE_LOG=2 with
    // PS2TK_HD_MOVIE_HEX=<n>; moving one half's packet into the other left rows missing from the letters). When a
    // half gets its new picture, the packets the game last drew into it are drawn again; the game's live draw goes
    // only into a half drawn this field, so no half gets its text twice.
    if (g_subsCacheField[gameHalf] != g_fieldNo)
    {
        g_subsCacheField[gameHalf] = g_fieldNo;
        g_subsCache[gameHalf].clear();
    }
    g_subsCache[gameHalf].push_back(SubsPacket{path, std::vector<uint8_t>(data, data + size)});
    for (uint32_t half = 1u; half <= 2u; ++half)
    {
        if (half == gameHalf || !(g_subsHalves & half) || g_subsReplayField[half] == g_fieldNo)
            continue;
        g_subsReplayField[half] = g_fieldNo; // once per field, at the first subtitle packet
        if (g_subsCacheField[half] + 2u < g_fieldNo)
            continue; // nothing drawn into that half lately: the text is gone
        for (const SubsPacket &p : g_subsCache[half])
        {
            dodpcsx2::gif(p.path, p.bytes.data(), static_cast<uint32_t>(p.bytes.size()));
            ++g_subsMoved;
        }
    }
    if (g_subsHalves & gameHalf)
        dodpcsx2::gif(path, data, size); // that half got a picture this field too (HD even field): draw as is
    // Tests: PS2TK_SUBS_SHOT=<dir> saves 6 fields once 150 packets were replayed in a movie other than the opening.
    static const char *shotDir = std::getenv("PS2TK_SUBS_SHOT");
    static bool shot = false;
    if (shotDir && !shot && g_lastId != 2 && g_subsMoved >= 150u)
    {
        shot = true;
        std::fprintf(stderr, "[hd-movie] subtitle shots into %s\n", shotDir);
        std::error_code ec;
        std::filesystem::create_directories(shotDir, ec);
        dodpcsx2::requestFieldShots(shotDir, 6u);
    }
    return true;
}

void ps2tkHdMovieGif(int path, const uint8_t *data, uint32_t size)
{
    const int id = g_ps2tkMovieId.load(std::memory_order_relaxed);
    if (id != g_lastId)
    {
        if (g_lastId >= 0)
        {
            if (logOn())
                flushLog(g_lastId);
            movieEnded(g_lastId);
        }
        g_lastId = id;
        g_hexDumps = 0;
        if (id >= 0)
            movieStarted(id);
    }
    if (id < 0 || path < 1 || path > 3)
        return;
    ++g_calls;
    g_pictureDoneInCall = false;
    g_halvesDone.clear();
    const uint64_t overlayBefore = g_stats.otherPrims;
    parse(g_parser[path], data, size);
    if (log2On())
    {
        if (g_stats.otherPrims != overlayBefore)
        {
            g_fieldOrder += 'S';
            // Budget per movie (the opening's skip fade used it all up): PS2TK_HD_MOVIE_HEX=<n>, default 6.
            static const int kHexBudget = []
            {
                const char *v = std::getenv("PS2TK_HD_MOVIE_HEX");
                return (v && *v) ? std::atoi(v) : 6;
            }();
            if (g_hexDumps < kHexBudget)
            {
                ++g_hexDumps;
                std::fprintf(stderr, "[hd-movie] overlay packet id %d field %llu half %u (halves %u) path %d, %u bytes:", id,
                             static_cast<unsigned long long>(g_fieldNo), g_subsPointsHalf, g_subsHalves, path, size);
                for (uint32_t i = 0; i < size && i < 4096u; i += 16u)
                {
                    uint64_t lo, hi;
                    std::memcpy(&lo, data + i, 8);
                    std::memcpy(&hi, data + i + 8, 8);
                    std::fprintf(stderr, "%s%016llx %016llx", (i % 32u) ? "  " : "\n  ", static_cast<unsigned long long>(hi),
                                 static_cast<unsigned long long>(lo));
                }
                std::fprintf(stderr, "\n");
            }
        }
        for (const uint32_t which : g_halvesDone)
            g_fieldOrder += which == 1u ? 'E' : 'O';
    }
    for (const uint32_t which : g_halvesDone)
        halfDone(which);
    if (!logOn())
        g_stats = Stats{};
}

// CSR.RESET (pcsx2gs_glue.cpp countedReset), game thread. The movie player's entry does not return to us when a movie
// ends or is skipped (its thread goes on into the title), but the player then unloads its IOP modules and resets the
// GS: once pictures have been drawn, that reset is the movie's end. (The reset at a movie's start comes before any.)
void ps2tkHdMovieReset()
{
    if (g_lastId < 0)
        return;
    if (g_pictureIndex == 0 && g_halfPoints[0] == 0 && g_halfPoints[1] == 0)
        return;
    if (logOn())
        flushLog(g_lastId);
    std::fprintf(stderr, "[movie] end id %d (GS reset)\n", g_lastId);
    movieEnded(g_lastId);
    g_ps2tkMovieId.store(-1);
    g_lastId = -1;
}

// Called once per field (vsync), game thread.
void ps2tkHdMovieField()
{
    if (g_lastId >= 0 && logOn())
        flushLog(g_lastId);
    ++g_fieldNo;
    // Tests: PS2TK_MOVIE_SHOT_AT=<picture> with PS2TK_SUBS_SHOT=<dir>: 6 fields saved once a movie reaches that picture.
    {
        static const char *dir = std::getenv("PS2TK_SUBS_SHOT");
        static const char *at = std::getenv("PS2TK_MOVIE_SHOT_AT");
        static bool done = false;
        if (dir && at && !done && g_lastId >= 0 && g_pictureIndex >= std::atoll(at))
        {
            done = true;
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            std::fprintf(stderr, "[hd-movie] movie %d picture %lld: shots into %s\n", g_lastId, static_cast<long long>(g_pictureIndex), dir);
            dodpcsx2::requestFieldShots(dir, 6u);
        }
    }
    if (g_subsHalves)
        ++g_subsFields;
    g_subsHalves = 0;
    g_subsPointsHalf = 0;
    // The movie can end without another packet: notice it here too.
    if (g_lastId >= 0 && g_ps2tkMovieId.load(std::memory_order_relaxed) < 0)
    {
        movieEnded(g_lastId);
        g_lastId = -1;
    }
}

// The game is closing (pcsx2gs_glue.cpp, before the GS shuts down): a movie being saved is finished as <name>.part.
void ps2tkHdMovieShutdown()
{
    std::unique_ptr<Dumper> d;
    {
        std::lock_guard lock(g_dumperMutex);
        d = std::move(g_dumper);
    }
    d.reset();
}

// Stop 50: "Save movies as they play" (Insert menu, live; it takes effect from the next movie).
void ps2tkHdMovieSaveSet(bool on)
{
    g_saveMovies.store(on);
}

bool ps2tkHdMovieSaving()
{
    return !dumpDir().empty();
}

// Stop 50: how many movies are saved (movies_original) and how many have an HD version (movies_hd), for the menus.
void ps2tkHdMovieCounts(int &saved, int &hd)
{
    saved = hd = 0;
    std::error_code ec;
    for (const auto &e : std::filesystem::directory_iterator(exeDir() / "movies_original", ec))
    {
        const std::string n = e.path().filename().string();
        int id = -1;
        if (std::sscanf(n.c_str(), "movie_%d_original.mkv", &id) == 1 && n.size() == 21u)
        {
            ++saved;
            if (!findHdFile(id).empty())
                ++hd;
        }
    }
}
