////////////////////////////////
//~ bgz: video: the decoder, done with FFmpeg
//
// The functions of video_decoder.h. This is the only file in the
// program that includes FFmpeg's headers or calls it: to decode with
// something else, write another file with the same functions and
// include that one at the end of video.c instead.
//
// FFmpeg is src\third_party\ffmpeg: its headers, the import libraries the
// program links against, and the DLLs, which build.bat copies next to the
// exe. It is the LGPL build, used as it comes: nothing of it is compiled
// into the program.
//
//    libavformat   opens the file and hands out its packets
//    libavcodec    decodes the video stream's packets into frames
//    libswscale    turns a frame, in whatever form the codec has it, into
//                  RGBA at the size asked for
//    libswresample turns sound, in whatever form its codec has it, into two
//                  channels of F32 at the rate asked for
//    libavutil     what the three share
//
// Decoding is on the graphics card where it can be (_VID_USE_GRAPHICS_CARD):
// the card has circuits for H.264, H.265 and a few more, which take a 4K
// frame in a fraction of the time the processor does. FFmpeg drives them
// through Windows (D3D11VA, or DXVA2 on what has no D3D11). The frame is
// then brought back from the card's memory to the program's, and from there
// on nothing is different: libswscale makes RGBA of it. The card's device
// is FFmpeg's own, not the renderer's - the frame does not stay on the card
// to be drawn from there, which would tie this file to the renderer.
//
// Where the card can't - a codec it has no circuit for, a form of H.265 it
// does not know, no card - decoding is on the processor, on as many threads
// as FFmpeg sees fit, as it was before. That is found out when the file is
// opened, by decoding its first frame there (Video_DecoderOpen), and the log
// says which of the two it is. A card that fails later, part way through a
// file, is given up on: the stream is opened again on the processor and goes
// on from where it was, picture and sound (_Video_FallBackToProcessor).
//
// FFmpeg's memory is its own (malloc): its libraries are DLLs with no way
// to be given an arena. Everything it allocates here is let go of in
// Video_DecoderClose.

// FFmpeg's headers are found through -Isrc\third_party\ffmpeg\include
// (build.bat): they include each other from there. They have fields named
// internal and global, which here are words for static: put aside while the
// headers are read.
#pragma push_macro("internal")
#pragma push_macro("global")
#undef internal
#undef global
#if defined(__clang__)
# pragma clang diagnostic push
# pragma clang diagnostic ignored "-Weverything"
#endif
#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
#include "libavutil/avutil.h"
#include "libavutil/error.h"
#include "libswscale/swscale.h"
#include "libswresample/swresample.h"
#include "libavutil/channel_layout.h"
#include "libavutil/hwcontext.h"
#include "libavutil/pixdesc.h"
#if defined(__clang__)
# pragma clang diagnostic pop
#endif
#pragma pop_macro("global")
#pragma pop_macro("internal")

// 0: every file is decoded on the processor.
#define _VID_USE_GRAPHICS_CARD 1

// Packets of the file read while looking for the other stream's: a file has
// its video and its sound in turns, and the one asked for is rarely the
// one that comes next.
typedef struct _Video_PacketNode _Video_PacketNode;
struct _Video_PacketNode {
   _Video_PacketNode* next;
   AVPacket*        packet;
};

typedef struct _Video_PacketQueue _Video_PacketQueue;
struct _Video_PacketQueue {
   _Video_PacketNode* first;
   _Video_PacketNode* last;
};

struct Video_Decoder {
   String8          path; // to say which file, when something goes wrong
   AVFormatContext* format;
   AVCodecContext*  codec;
   int              stream_idx;
   AVPacket*        packet;
   AVFrame*         frame;
   struct SwsContext* scale;
   // What scale was made for, and told of the frames' colours: made again
   // and told again when one of them changes.
   int              scale_width;
   int              scale_height;
   int              scale_format;
   int              scale_range;
   int              scale_space;

   //- bgz: decoding on the graphics card. card is 0 when it is not used
   AVBufferRef* card;        // FFmpeg's device on it
   int          card_format; // the form a frame still on the card has (enum AVPixelFormat)
   AVFrame*     card_frame;  // a frame brought back from it
   // frame holds the file's first frame, decoded in Video_DecoderOpen to find
   // out whether the card takes the stream: it is the next given out.
   B32          has_first_frame;
   // After giving up on the card part way through: the video's frames up to
   // skip_until_s and the sound up to sound_skip_until_s were given out
   // already, and are not given again.
   F64          skip_until_s;
   F64          sound_skip_until_s;

   Vec2S32 size;         // of the frames given out
   F64     seconds_per_tick; // the stream's time base
   S64     start_ticks;  // the time of the stream's first frame, which is given out as 0
   F64     frame_s;      // how long a frame lasts, if the file says. Else 0
   F64     last_time_s;  // of the last frame given out
   B32     is_draining;  // the file's packets are all read: the codec is giving up what it holds

   // Since the last seek: how many frames came out, and whether it was to
   // the very start. A seek that lands past a file's last keyframe before
   // the time - a .ts with one keyframe at its start does this - gives no
   // frame at all, and is tried again from the start.
   U64 frames_since_seek;
   B32 seek_was_to_start;
   B32 gave_frame; // since the last seek: last_time_s is then the last frame's

   //- bgz: reading the file for two streams
   B32              file_ended; // there are no more packets to read
   _Video_PacketQueue video_packets;
   _Video_PacketQueue sound_packets;

   //- bgz: sound. sound_codec is 0 if the file has none, or none was asked for
   int                sound_stream_idx;
   AVCodecContext*    sound_codec;
   AVFrame*           sound_frame;
   struct SwrContext* sound_convert;
   S32                sound_rate;             // of what is given out
   int                sound_in_rate;          // what sound_convert was made for:
   int                sound_in_format;        // made again when the file's sound
   int                sound_in_channels;      // changes form part way through
   F64                sound_seconds_per_tick;
   F64                sound_zero_s;           // the video's start, which is time 0 for the sound too
   B32                sound_is_draining;
   F64                sound_next_s;           // when the sound after the last decoded is heard
   F64                sound_given_s;          // the end of the sound given out, since the last seek. 0: none yet

   // Decoded sound not given out yet: a frame of the file's sound is
   // usually more than is asked for at once.
   F32* sound_pending;       // FFmpeg's memory (av_realloc)
   U64  sound_pending_cap;   // in frames
   U64  sound_pending_first;
   U64  sound_pending_count;
   F64  sound_pending_time_s; // of the first not given out
};

PRIVATE void
_Video_PacketQueueClear(_Video_PacketQueue* queue) {
   for (_Video_PacketNode* node = queue->first, *next = 0; node != 0; node = next) {
      next = node->next;
      av_packet_free(&node->packet);
      av_free(node);
   }
   queue->first = 0;
   queue->last = 0;
}

// The next packet of the video (want_sound 0) or of the sound, into
// decoder->packet, which the caller unrefs. 0 when there are no more.
// Packets of the other stream met on the way are kept for when it asks.
PRIVATE B32
_Video_NextPacket(Video_Decoder* decoder, B32 want_sound) {
   B32               result = 0;
   _Video_PacketQueue* mine = want_sound ? &decoder->sound_packets : &decoder->video_packets;
   _Video_PacketQueue* others = want_sound ? &decoder->video_packets : &decoder->sound_packets;
   int               my_idx = want_sound ? decoder->sound_stream_idx : decoder->stream_idx;
   int               other_idx = want_sound ? decoder->stream_idx : (decoder->sound_codec != 0 ? decoder->sound_stream_idx : -1);

   if (mine->first != 0) {
      _Video_PacketNode* node = mine->first;
      mine->first = node->next;
      if (mine->first == 0) {
         mine->last = 0;
      }
      av_packet_unref(decoder->packet);
      av_packet_move_ref(decoder->packet, node->packet);
      av_packet_free(&node->packet);
      av_free(node);
      result = 1;
   }

   while (!result && !decoder->file_ended) {
      if (av_read_frame(decoder->format, decoder->packet) < 0) {
         // The end of the file - or it can't be read further, which is the
         // end of what can be played.
         decoder->file_ended = 1;
         break;
      }
      if (decoder->packet->stream_index == my_idx) {
         result = 1;
      } else if (decoder->packet->stream_index == other_idx) {
         _Video_PacketNode* node = (_Video_PacketNode*)av_mallocz(sizeof(_Video_PacketNode));
         AVPacket*        kept = av_packet_alloc();
         if (node != 0 && kept != 0) {
            av_packet_move_ref(kept, decoder->packet);
            node->packet = kept;
            if (others->last != 0) {
               others->last->next = node;
            } else {
               others->first = node;
            }
            others->last = node;
         } else {
            av_free(node);
            av_packet_free(&kept);
            av_packet_unref(decoder->packet);
         }
      } else {
         av_packet_unref(decoder->packet);
      }
   }

   return result;
}

// After the file has been sought in: what was read and decoded from where
// it was is let go of, for the video and the sound both.
PRIVATE void
_Video_AfterSeek(Video_Decoder* decoder) {
   _Video_PacketQueueClear(&decoder->video_packets);
   _Video_PacketQueueClear(&decoder->sound_packets);
   decoder->file_ended = 0;

   if (decoder->codec != 0) {
      avcodec_flush_buffers(decoder->codec);
   }
   decoder->is_draining = 0;
   decoder->frames_since_seek = 0;
   decoder->gave_frame = 0;
   // The first frame, if it was held, is from where the file was.
   decoder->has_first_frame = 0;
   av_frame_unref(decoder->frame);

   if (decoder->sound_codec != 0) {
      avcodec_flush_buffers(decoder->sound_codec);
      decoder->sound_is_draining = 0;
      decoder->sound_pending_count = 0;
      decoder->sound_given_s = 0;
      // Made again at the next sound: it holds a little of the old.
      swr_free(&decoder->sound_convert);
   }
}

// The stream whose time base seconds_per_tick and start_ticks are in, and
// which seeks go by: the video's, or the sound's in a file with no picture.
PRIVATE int
_Video_ClockStream(Video_Decoder* decoder) {
   return (decoder->stream_idx >= 0) ? decoder->stream_idx : decoder->sound_stream_idx;
}

// To the first byte of the file, which is always before the first
// keyframe, for the formats that are a plain run of packets (.ts, .mpg).
// Else to the first frame's time: a format with an index of its own - .mkv
// - takes a seek to a byte without saying no, and then reads from wherever
// it was.
PRIVATE void
_Video_SeekToStart(Video_Decoder* decoder) {
   int error = -1;
   int format_flags = decoder->format->iformat->flags;
   if ((format_flags & AVFMT_TS_DISCONT) && !(format_flags & AVFMT_NO_BYTE_SEEK)) {
      error = av_seek_frame(decoder->format, _Video_ClockStream(decoder), 0, AVSEEK_FLAG_BYTE);
   }
   if (error < 0) {
      av_seek_frame(decoder->format, _Video_ClockStream(decoder), decoder->start_ticks, AVSEEK_FLAG_BACKWARD);
   }
   _Video_AfterSeek(decoder);
   decoder->seek_was_to_start = 1;
   decoder->sound_next_s = 0;
}

// What FFmpeg has to say about one of its error codes.
PRIVATE String8
_Video_FFmpegError(Arena* arena, int code) {
   char text[AV_ERROR_MAX_STRING_SIZE] = {0};
   av_strerror(code, text, sizeof(text));
   String8 result = PushStr8Copy(arena, Str8CString(text));
   return result;
}

// FFmpeg asks which of the forms a stream's frames can come out in is
// wanted: the card's, if it is among them. If it is not - the card has no
// circuit for this stream after all - FFmpeg's own choice, which is the
// processor.
PRIVATE enum AVPixelFormat
_Video_PickFormat(AVCodecContext* codec, const enum AVPixelFormat* formats) {
   Video_Decoder* decoder = (Video_Decoder*)codec->opaque;
   for (const enum AVPixelFormat* format = formats; *format != AV_PIX_FMT_NONE; format += 1) {
      if ((int)*format == decoder->card_format) {
         return *format;
      }
   }
   return avcodec_default_get_format(codec, formats);
}

// Makes decoder->codec for the video stream and starts it: on the graphics
// card if use_card and the card has a decoder for the stream, else on the
// processor. Returns FFmpeg's error, under 0, if it could not be started;
// decoder->codec is then 0.
PRIVATE int
_Video_OpenVideoCodec(Video_Decoder* decoder, const AVCodec* codec, B32 use_card) {
   AVStream* stream = decoder->format->streams[decoder->stream_idx];
   int       error = 0;

   decoder->codec = avcodec_alloc_context3(codec);
   if (decoder->codec == 0) {
      return AVERROR(ENOMEM);
   }
   error = avcodec_parameters_to_context(decoder->codec, stream->codecpar);

   if (error >= 0) {
      //- bgz: the card, if it has a decoder for this: D3D11 first
      if (use_card && _VID_USE_GRAPHICS_CARD) {
         enum AVHWDeviceType kinds[] = {AV_HWDEVICE_TYPE_D3D11VA, AV_HWDEVICE_TYPE_DXVA2};
         for (U64 kind_idx = 0; kind_idx < ArrayCount(kinds) && decoder->card == 0; kind_idx += 1) {
            for (int i = 0;; i += 1) {
               const AVCodecHWConfig* config = avcodec_get_hw_config(codec, i);
               if (config == 0) {
                  break;
               }
               if ((config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) && config->device_type == kinds[kind_idx]) {
                  if (av_hwdevice_ctx_create(&decoder->card, kinds[kind_idx], 0, 0, 0) >= 0) {
                     decoder->card_format = (int)config->pix_fmt;
                  } else {
                     decoder->card = 0;
                  }
                  break;
               }
            }
         }
         if (decoder->card != 0) {
            decoder->codec->hw_device_ctx = av_buffer_ref(decoder->card);
            decoder->codec->opaque = decoder;
            decoder->codec->get_format = _Video_PickFormat;
            if (decoder->codec->hw_device_ctx == 0) {
               av_buffer_unref(&decoder->card);
               decoder->codec->get_format = avcodec_default_get_format;
            }
         }
      }

      // On the processor, 0: as many threads as FFmpeg sees fit. On the
      // card, one: the card does the decoding, and the thread only hands it
      // the packets. More would each hold frames of their own on the card,
      // and give each frame out that many frames later. If FFmpeg finds at
      // the first frame that the card can't after all, the codec is opened
      // again on the processor with its threads (Video_DecoderOpen).
      decoder->codec->thread_count = (decoder->card != 0) ? 1 : 0;
      error = avcodec_open2(decoder->codec, codec, 0);
   }

   if (error < 0) {
      avcodec_free_context(&decoder->codec);
      av_buffer_unref(&decoder->card);
   }
   return error;
}

// The card is let go of, and the video stream's codec is made again on the
// processor. Where the file is read from is not changed: the caller seeks.
// Returns FFmpeg's error, under 0, if the processor can't either.
PRIVATE int
_Video_ReopenOnProcessor(Video_Decoder* decoder) {
   const AVCodec* codec = decoder->codec->codec;
   avcodec_free_context(&decoder->codec);
   av_buffer_unref(&decoder->card);
   decoder->has_first_frame = 0;
   av_frame_unref(decoder->frame);
   av_frame_unref(decoder->card_frame);
   int error = _Video_OpenVideoCodec(decoder, codec, 0);
   return error;
}

// The codec's next frame, into decoder->frame: 0, or FFmpeg's error -
// AVERROR_EOF at the end of the file, AVERROR(EAGAIN) if the codec wants
// more after being told there is none.
//
// The codec is asked for a frame. When it wants more of the file first, it
// is fed the next packet of the video stream and asked again - several
// packets can go in before a frame comes out, and several frames can come
// out of one.
PRIVATE int
_Video_ReceiveFrame(Video_Decoder* decoder) {
   if (decoder->has_first_frame) {
      decoder->has_first_frame = 0;
      return 0;
   }

   int error = 0;
   for (;;) {
      error = avcodec_receive_frame(decoder->codec, decoder->frame);
      if (error == 0) {
         decoder->frames_since_seek += 1;
         break;
      }
      if (error == AVERROR_EOF && decoder->frames_since_seek == 0 && !decoder->seek_was_to_start) {
         // A seek that found nothing to decode: from the start instead.
         _Video_SeekToStart(decoder);
         continue;
      }
      if (error != AVERROR(EAGAIN) || decoder->is_draining) {
         break;
      }

      if (_Video_NextPacket(decoder, 0)) {
         // A packet it can't take is passed over: one bad one does not end
         // the video.
         avcodec_send_packet(decoder->codec, decoder->packet);
         av_packet_unref(decoder->packet);
      } else {
         // No more of the file. A packet of nothing tells the codec to give
         // up the frames it is holding.
         decoder->is_draining = 1;
         avcodec_send_packet(decoder->codec, 0);
      }
   }
   return error;
}

void
Video_DecoderClose(Video_Decoder* decoder) {
   if (decoder == 0) {
      return;
   }
   // Each of these takes a pointer to nothing in its stride.
   _Video_PacketQueueClear(&decoder->video_packets);
   _Video_PacketQueueClear(&decoder->sound_packets);
   swr_free(&decoder->sound_convert);
   av_freep(&decoder->sound_pending);
   av_frame_free(&decoder->sound_frame);
   avcodec_free_context(&decoder->sound_codec);
   sws_freeContext(decoder->scale);
   av_frame_free(&decoder->frame);
   av_frame_free(&decoder->card_frame);
   av_packet_free(&decoder->packet);
   avcodec_free_context(&decoder->codec);
   av_buffer_unref(&decoder->card);
   avformat_close_input(&decoder->format);
}

// The file's video stream, into decoder->stream_idx, and its codec: 0 if
// it has none. A song's cover picture is a stream of one frame, and not a
// video.
PRIVATE B32
_Video_FindPicture(Video_Decoder* decoder, const AVCodec** codec_out) {
   decoder->stream_idx = av_find_best_stream(decoder->format, AVMEDIA_TYPE_VIDEO, -1, -1, codec_out, 0);
   if (decoder->stream_idx >= 0 && (decoder->format->streams[decoder->stream_idx]->disposition & AV_DISPOSITION_ATTACHED_PIC)) {
      decoder->stream_idx = -1;
   }
   if (decoder->stream_idx < 0 || *codec_out == 0) {
      decoder->stream_idx = -1;
      return 0;
   }
   return 1;
}

// A file with no picture: its sound alone, which then keeps the time and is
// what seeks go by. 1 if it can be played.
PRIVATE B32
_Video_OpenSoundOnly(Video_Decoder* decoder, S32 sound_rate, Video_DecoderInfo* info_out) {
   const AVCodec* sound_codec = 0;
   int            sound_idx = av_find_best_stream(decoder->format, AVMEDIA_TYPE_AUDIO, -1, -1, &sound_codec, 0);
   if (sound_idx < 0 || sound_codec == 0) {
      return 0;
   }

   AVStream* stream = decoder->format->streams[sound_idx];
   decoder->sound_codec = avcodec_alloc_context3(sound_codec);
   decoder->sound_frame = av_frame_alloc();
   decoder->packet = av_packet_alloc();
   decoder->frame = av_frame_alloc(); // never decoded into: what a seek lets go of
   B32 result = (decoder->sound_codec != 0 && decoder->sound_frame != 0 && decoder->packet != 0 && decoder->frame != 0 &&
                 avcodec_parameters_to_context(decoder->sound_codec, stream->codecpar) >= 0 &&
                 avcodec_open2(decoder->sound_codec, sound_codec, 0) >= 0);
   if (result) {
      decoder->sound_stream_idx = sound_idx;
      decoder->sound_rate = sound_rate;
      decoder->sound_seconds_per_tick = av_q2d(stream->time_base);
      decoder->seconds_per_tick = decoder->sound_seconds_per_tick;
      decoder->start_ticks = (stream->start_time != AV_NOPTS_VALUE) ? stream->start_time : 0;
      decoder->sound_zero_s = (F64)decoder->start_ticks * decoder->seconds_per_tick;

      F64 duration_s = 0;
      if (stream->duration != AV_NOPTS_VALUE && stream->duration > 0) {
         duration_s = (F64)stream->duration * decoder->seconds_per_tick;
      } else if (decoder->format->duration != AV_NOPTS_VALUE && decoder->format->duration > 0) {
         duration_s = (F64)decoder->format->duration / (F64)AV_TIME_BASE;
      }
      info_out->size = V2S32(0, 0);
      info_out->duration_s = duration_s;
      info_out->frames_per_second = 0;
      info_out->has_sound = 1;
      LogInfoF("Sound %S: decoded with %s\n", decoder->path, sound_codec->name);
   }
   return result;
}

Video_Decoder*
Video_DecoderOpen(Arena* arena, String8 path, S32 max_dim, S32 sound_rate, Video_DecoderInfo* info_out) {
   Video_Decoder* decoder = PushArray(arena, Video_Decoder, 1);
   decoder->path = PushStr8Copy(arena, path);
   decoder->stream_idx = -1;
   decoder->sound_stream_idx = -1;
   decoder->seek_was_to_start = 1; // a file opened is at its start

   // Only what goes wrong, to the console. Why a file can't be played is
   // logged below, for the program's own log.
   av_log_set_level(AV_LOG_ERROR);

   B32  is_open = 0;
   Temp scratch = ScratchBegin(&arena, 1);

   // FFmpeg takes the path as UTF-8, ended with a 0, on Windows too.
   String8 path_z = PushStr8Copy(scratch.arena, path);

   const AVCodec* codec = 0;
   int            error = avformat_open_input(&decoder->format, (char*)path_z.str, 0, 0);
   if (error < 0) {
      LogUserErrorF("Could not open %S as a video: %S\n", path, _Video_FFmpegError(scratch.arena, error));
   } else if ((error = avformat_find_stream_info(decoder->format, 0)) < 0) {
      LogUserErrorF("Could not read what is in %S: %S\n", path, _Video_FFmpegError(scratch.arena, error));
   } else if (!_Video_FindPicture(decoder, &codec)) {
      // A sound file, if its sound can be played. Everything else asks
      // decoder->codec, which stays 0, whether there is a picture.
      is_open = (sound_rate > 0 && _Video_OpenSoundOnly(decoder, sound_rate, info_out));
      if (!is_open) {
         LogUserErrorF("%S has no video or sound in it that can be decoded\n", path);
      }
   } else {
      AVStream* stream = decoder->format->streams[decoder->stream_idx];

      // On the card, and if that will not even start, on the processor.
      error = _Video_OpenVideoCodec(decoder, codec, 1);
      if (error < 0) {
         error = _Video_OpenVideoCodec(decoder, codec, 0);
      }
      if (error < 0) {
         LogUserErrorF("Could not start the %s decoder for %S: %S\n", codec->name, path,
                       _Video_FFmpegError(scratch.arena, error));
      } else if (decoder->codec->width <= 0 || decoder->codec->height <= 0) {
         LogUserErrorF("%S does not say how big its picture is\n", path);
      } else {
         decoder->packet = av_packet_alloc();
         decoder->frame = av_frame_alloc();
         decoder->card_frame = av_frame_alloc();
         is_open = (decoder->packet != 0 && decoder->frame != 0 && decoder->card_frame != 0);
         if (!is_open) {
            LogUserErrorF("Out of memory opening %S\n", path);
         }
      }

      if (is_open) {
         //- bgz: how big the frames come out
         //
         // Pixels that are not square are made so: the width is the one
         // changed. Then the whole is made smaller if it is over max_dim.
         F64        width = (F64)decoder->codec->width;
         F64        height = (F64)decoder->codec->height;
         AVRational pixel_shape = av_guess_sample_aspect_ratio(decoder->format, stream, 0);
         if (pixel_shape.num > 0 && pixel_shape.den > 0) {
            width = width * (F64)pixel_shape.num / (F64)pixel_shape.den;
         }
         F64 longest = Max(width, height);
         if (max_dim > 0 && longest > (F64)max_dim) {
            width = width * (F64)max_dim / longest;
            height = height * (F64)max_dim / longest;
         }
         decoder->size = V2S32(Max((S32)(width + 0.5), 1), Max((S32)(height + 0.5), 1));

         //- bgz: time
         decoder->seconds_per_tick = av_q2d(stream->time_base);
         decoder->start_ticks = (stream->start_time != AV_NOPTS_VALUE) ? stream->start_time : 0;

         AVRational rate = av_guess_frame_rate(decoder->format, stream, 0);
         F64        frames_per_second = (rate.num > 0 && rate.den > 0) ? av_q2d(rate) : 0;
         decoder->frame_s = (frames_per_second > 0) ? 1.0 / frames_per_second : 0;

         F64 duration_s = 0;
         if (stream->duration != AV_NOPTS_VALUE && stream->duration > 0) {
            duration_s = (F64)stream->duration * decoder->seconds_per_tick;
         } else if (decoder->format->duration != AV_NOPTS_VALUE && decoder->format->duration > 0) {
            duration_s = (F64)decoder->format->duration / (F64)AV_TIME_BASE;
         }

         info_out->size = decoder->size;
         info_out->duration_s = duration_s;
         info_out->frames_per_second = frames_per_second;

         //- bgz: sound, if it is wanted and the file has some
         //
         // The stream that goes with the video. A file whose sound can't be
         // decoded still plays, without it.
         const AVCodec* sound_codec = 0;
         int sound_idx = (sound_rate > 0) ? av_find_best_stream(decoder->format, AVMEDIA_TYPE_AUDIO, -1, decoder->stream_idx,
                                                                 &sound_codec, 0)
                                          : -1;
         if (sound_idx >= 0 && sound_codec != 0) {
            AVStream* sound_stream = decoder->format->streams[sound_idx];
            decoder->sound_codec = avcodec_alloc_context3(sound_codec);
            decoder->sound_frame = av_frame_alloc();
            B32 sound_is_open = (decoder->sound_codec != 0 && decoder->sound_frame != 0 &&
                                 avcodec_parameters_to_context(decoder->sound_codec, sound_stream->codecpar) >= 0 &&
                                 avcodec_open2(decoder->sound_codec, sound_codec, 0) >= 0);
            if (sound_is_open) {
               decoder->sound_stream_idx = sound_idx;
               decoder->sound_rate = sound_rate;
               decoder->sound_seconds_per_tick = av_q2d(sound_stream->time_base);
               decoder->sound_zero_s = (F64)decoder->start_ticks * decoder->seconds_per_tick;
               info_out->has_sound = 1;

               // Sound that goes on past the last frame is played to its
               // end, so the video is as long as its sound.
               if (sound_stream->duration != AV_NOPTS_VALUE && sound_stream->duration > 0) {
                  S64 sound_start = (sound_stream->start_time != AV_NOPTS_VALUE) ? sound_stream->start_time : 0;
                  F64 sound_end_s = (F64)(sound_start + sound_stream->duration) * decoder->sound_seconds_per_tick -
                                    decoder->sound_zero_s;
                  info_out->duration_s = Max(info_out->duration_s, sound_end_s);
               }
            } else {
               LogUserErrorF("The sound of %S can't be decoded (%s): it plays without\n", path, sound_codec->name);
               av_frame_free(&decoder->sound_frame);
               avcodec_free_context(&decoder->sound_codec);
            }
         }

         //- bgz: the card or the processor
         //
         // Whether the card takes the stream is only known once FFmpeg has
         // read the stream's first headers and asked _Video_PickFormat. So the
         // first frame is decoded now, and held for the first
         // Video_DecoderNextFrame. Now and not on the player's thread because
         // the log is the main thread's: what another thread logs is lost.
         // After the sound is opened, so that its packets read on the way
         // are kept.
         if (decoder->card != 0) {
            int first_error = _Video_ReceiveFrame(decoder);
            if (first_error == 0 && decoder->frame->format == decoder->card_format) {
               decoder->has_first_frame = 1;
               LogInfoF("Video %S: decoded on the graphics card (%s, %s)\n", path, codec->name,
                        av_hwdevice_get_type_name(((AVHWDeviceContext*)decoder->card->data)->type));
            } else {
               // The card has no decoder for this form of the stream after
               // all (a 4:2:2 H.264, say), or failed at its first frame. The
               // codec is made again for the processor, with its threads,
               // and the file read again from its start.
               if (first_error == 0 || first_error == AVERROR_EOF || first_error == AVERROR(EAGAIN)) {
                  LogInfoF("Video %S: decoded on the processor (%s): the graphics card has no decoder for it\n", path,
                           codec->name);
               } else {
                  LogInfoF("Video %S: decoded on the processor (%s): the graphics card could not decode it: %S\n", path,
                           codec->name, _Video_FFmpegError(scratch.arena, first_error));
               }
               error = _Video_ReopenOnProcessor(decoder);
               if (error < 0) {
                  LogUserErrorF("Could not start the %s decoder for %S: %S\n", codec->name, path,
                                _Video_FFmpegError(scratch.arena, error));
                  is_open = 0;
               } else {
                  _Video_SeekToStart(decoder);
               }
            }
         } else {
            LogInfoF("Video %S: decoded on the processor (%s)%s\n", path, codec->name,
                     _VID_USE_GRAPHICS_CARD ? ": the graphics card has no decoder for it" : "");
         }
      }
   }

   ScratchEnd(scratch);

   if (!is_open) {
      Video_DecoderClose(decoder);
      decoder = 0;
   }
   return decoder;
}

// The card has failed part way through the file: the stream is decoded on
// the processor from here on, picked up where it was. 0 if the processor
// can't either.
//
// The file is sought back to the keyframe before the last frame given out,
// which takes the sound back with it: the frames and the sound from there up
// to what was given out are decoded again and passed over, so that the
// player sees neither go back.
//
// What is logged here is lost - this is the player's thread, and the log is
// the main thread's.
PRIVATE B32
_Video_FallBackToProcessor(Video_Decoder* decoder) {
   if (decoder->card == 0) {
      return 0;
   }

   // No frame given since the last seek: last_time_s is the time sought
   // to, and the player passes over what is before it itself.
   F64 resume_s = decoder->last_time_s;
   F64 skip_s = decoder->gave_frame ? resume_s : 0;
   F64 sound_resume_s = decoder->sound_given_s;
   B32 result = (_Video_ReopenOnProcessor(decoder) >= 0);
   if (result) {
      Video_DecoderSeek(decoder, resume_s);
      decoder->skip_until_s = skip_s;
      decoder->sound_skip_until_s = sound_resume_s;
   }
   return result;
}

// What the next frame of the file is, and when: 1 and the frame, 0 if there
// is none. *card_failed_out: the card failed at it, and nothing was given.
PRIVATE B32
_Video_NextFrame(Video_Decoder* decoder, U8* pixels, F64* time_s_out, B32* card_failed_out) {
   *card_failed_out = 0;

   int error = _Video_ReceiveFrame(decoder);
   if (error != 0) {
      // AVERROR_EOF: the end. EAGAIN: asked for more after being told there
      // is none. Anything else: it can't go on - which on the card is for
      // the processor to take over.
      if (error != AVERROR_EOF && error != AVERROR(EAGAIN)) {
         if (decoder->card != 0) {
            *card_failed_out = 1;
         } else {
            Temp scratch = ScratchBegin(0, 0);
            LogUserErrorF("%S stopped decoding: %S\n", decoder->path, _Video_FFmpegError(scratch.arena, error));
            ScratchEnd(scratch);
         }
      }
      return 0;
   }

   AVFrame* frame = decoder->frame;
   S64      ticks = frame->best_effort_timestamp;

   //- bgz: when it is shown
   F64 time_s = 0;
   if (ticks != AV_NOPTS_VALUE) {
      time_s = (F64)(ticks - decoder->start_ticks) * decoder->seconds_per_tick;
   } else {
      // The file does not say: a frame after the last.
      time_s = decoder->last_time_s + ((decoder->frame_s > 0) ? decoder->frame_s : 0.04);
   }
   time_s = Max(time_s, 0.0);
   *time_s_out = time_s;

   // After a fall back to the processor: a frame given out before it is
   // not given again, nor brought back or made RGBA.
   if (decoder->skip_until_s > 0 && time_s <= decoder->skip_until_s) {
      av_frame_unref(frame);
      return 1;
   }
   decoder->skip_until_s = 0;

   //- bgz: a frame that is on the card: brought back to the program's memory
   //
   // The copy is as tall as the picture, not as the card's surface, which
   // is a few rows taller (a whole number of the codec's blocks): FFmpeg
   // sets the copy's size from the frame's.
   if (decoder->card != 0 && frame->format == decoder->card_format) {
      av_frame_unref(decoder->card_frame);
      error = av_hwframe_transfer_data(decoder->card_frame, frame, 0);
      // The copy has the pixels only. What the frame says of its colours
      // goes with it: a full range video (a phone's, often) would otherwise
      // be made RGBA as if it were the usual range, and look harsh.
      if (error >= 0) {
         av_frame_copy_props(decoder->card_frame, frame);
      }
      av_frame_unref(frame);
      if (error < 0) {
         *card_failed_out = 1;
         return 0;
      }
      frame = decoder->card_frame;
   }
   // Given out: a fall back after this picks up after it. Not before the
   // copy, which is where the card can fail - the frame it fails at is
   // decoded again on the processor.
   decoder->last_time_s = time_s;
   decoder->gave_frame = 1;

   //- bgz: to RGBA, at the size given out
   //
   // The context is kept from frame to frame, and made again only if the
   // frames change size or form part way through, as some files' do.
   B32 result = 1;
   B32 is_new_form = (frame->width != decoder->scale_width || frame->height != decoder->scale_height ||
                      frame->format != decoder->scale_format || (int)frame->color_range != decoder->scale_range ||
                      (int)frame->colorspace != decoder->scale_space || decoder->scale == 0);
   decoder->scale = sws_getCachedContext(decoder->scale, frame->width, frame->height, (enum AVPixelFormat)frame->format,
                                         decoder->size.x, decoder->size.y, AV_PIX_FMT_RGBA, SWS_BILINEAR, 0, 0, 0);
   if (decoder->scale != 0 && is_new_form) {
      // libswscale goes by the form of the pixels alone: told here which
      // range they use and how their colour is worked out, as the file
      // says. Where it says nothing, libswscale's own guess (BT.601), as
      // before. Both decoders give the same, so the card and the processor
      // make the same RGBA of a frame.
      decoder->scale_width = frame->width;
      decoder->scale_height = frame->height;
      decoder->scale_format = frame->format;
      decoder->scale_range = (int)frame->color_range;
      decoder->scale_space = (int)frame->colorspace;
      const AVPixFmtDescriptor* form = av_pix_fmt_desc_get((enum AVPixelFormat)frame->format);
      if (form != 0 && !(form->flags & AV_PIX_FMT_FLAG_RGB)) {
         // The yuvj forms are full range whatever the frame says.
         enum AVPixelFormat format = (enum AVPixelFormat)frame->format;
         int is_full_range = (frame->color_range == AVCOL_RANGE_JPEG || format == AV_PIX_FMT_YUVJ420P ||
                              format == AV_PIX_FMT_YUVJ422P || format == AV_PIX_FMT_YUVJ444P ||
                              format == AV_PIX_FMT_YUVJ440P || format == AV_PIX_FMT_YUVJ411P);
         sws_setColorspaceDetails(decoder->scale, sws_getCoefficients((int)frame->colorspace), is_full_range,
                                  sws_getCoefficients(SWS_CS_DEFAULT), 1, 0, 1 << 16, 1 << 16);
      }
   }
   if (decoder->scale == 0) {
      LogUserErrorF("%S has frames in a form that can't be shown\n", decoder->path);
      result = 0;
   } else {
      uint8_t* dst_planes[4] = {pixels, 0, 0, 0};
      int      dst_strides[4] = {decoder->size.x * 4, 0, 0, 0};
      sws_scale(decoder->scale, (const uint8_t* const*)frame->data, frame->linesize, 0, frame->height, dst_planes,
                dst_strides);
   }
   av_frame_unref(frame);

   return result;
}

B32
Video_DecoderNextFrame(Video_Decoder* decoder, U8* pixels, F64* time_s_out) {
   if (decoder->codec == 0) {
      return 0; // sound alone: no frames
   }
   for (;;) {
      B32 card_failed = 0;
      B32 result = _Video_NextFrame(decoder, pixels, time_s_out, &card_failed);
      if (card_failed) {
         if (_Video_FallBackToProcessor(decoder)) {
            continue;
         }
         LogUserErrorF("%S stopped decoding\n", decoder->path);
         return 0;
      }
      // A frame passed over after a fall back: the next.
      if (result && decoder->skip_until_s > 0) {
         continue;
      }
      return result;
   }
}

// A frame of the file's sound, just decoded, into sound_pending as two
// channels of F32 at the rate given out.
PRIVATE void
_Video_ConvertSound(Video_Decoder* decoder) {
   AVFrame* frame = decoder->sound_frame;
   int      channels = frame->ch_layout.nb_channels;

   //- bgz: the converter, for sound in this form
   if (decoder->sound_convert == 0 || decoder->sound_in_rate != frame->sample_rate ||
       decoder->sound_in_format != frame->format || decoder->sound_in_channels != channels) {
      swr_free(&decoder->sound_convert);

      AVChannelLayout out_layout = AV_CHANNEL_LAYOUT_STEREO;
      AVChannelLayout in_layout = {0};
      if (frame->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC || channels <= 0) {
         // The file does not say which channel is which: the usual ones
         // for that many.
         av_channel_layout_default(&in_layout, (channels > 0) ? channels : 2);
      } else {
         av_channel_layout_copy(&in_layout, &frame->ch_layout);
      }
      int error = swr_alloc_set_opts2(&decoder->sound_convert, &out_layout, AV_SAMPLE_FMT_FLT, decoder->sound_rate, &in_layout,
                                      (enum AVSampleFormat)frame->format, frame->sample_rate, 0, 0);
      if (error < 0 || swr_init(decoder->sound_convert) < 0) {
         swr_free(&decoder->sound_convert);
      }
      av_channel_layout_uninit(&in_layout);

      decoder->sound_in_rate = frame->sample_rate;
      decoder->sound_in_format = frame->format;
      decoder->sound_in_channels = channels;
   }

   decoder->sound_pending_first = 0;
   decoder->sound_pending_count = 0;
   if (decoder->sound_convert == 0) {
      return; // sound in a form that can't be converted: none
   }

   //- bgz: when it is heard
   //
   // The converter holds back a few samples of what it was given before:
   // what comes out now begins that much earlier than this frame does.
   F64 held_s = (F64)swr_get_delay(decoder->sound_convert, decoder->sound_rate) / (F64)decoder->sound_rate;
   S64 ticks = frame->best_effort_timestamp;
   F64 time_s = decoder->sound_next_s;
   if (ticks != AV_NOPTS_VALUE) {
      time_s = (F64)ticks * decoder->sound_seconds_per_tick - decoder->sound_zero_s - held_s;
   }

   //- bgz: convert
   int out_cap = swr_get_out_samples(decoder->sound_convert, frame->nb_samples);
   if (out_cap > 0) {
      if ((U64)out_cap > decoder->sound_pending_cap) {
         F32* grown = (F32*)av_realloc(decoder->sound_pending, (size_t)out_cap * 2 * sizeof(F32));
         if (grown != 0) {
            decoder->sound_pending = grown;
            decoder->sound_pending_cap = (U64)out_cap;
         }
      }
      if ((U64)out_cap <= decoder->sound_pending_cap) {
         uint8_t* out_planes[1] = {(uint8_t*)decoder->sound_pending};
         int      got = swr_convert(decoder->sound_convert, out_planes, out_cap, (const uint8_t**)frame->extended_data,
                                    frame->nb_samples);
         if (got > 0) {
            decoder->sound_pending_count = (U64)got;
            decoder->sound_pending_time_s = time_s;
            decoder->sound_next_s = time_s + (F64)got / (F64)decoder->sound_rate;
         }
      }
   }
}

U64
Video_DecoderNextSound(Video_Decoder* decoder, F32* samples, U64 frame_cap, F64* time_s_out) {
   if (decoder->sound_codec == 0 || frame_cap == 0) {
      return 0;
   }

   // As for the video: the codec is asked, and fed the sound's next packet
   // when it wants more first.
   while (decoder->sound_pending_count == 0) {
      int error = avcodec_receive_frame(decoder->sound_codec, decoder->sound_frame);
      if (error == 0) {
         _Video_ConvertSound(decoder);
         av_frame_unref(decoder->sound_frame);

         // After a fall back to the processor: the part given out before it
         // is passed over, to the sample.
         if (decoder->sound_skip_until_s > 0 && decoder->sound_pending_count != 0) {
            F64 given_s = decoder->sound_skip_until_s - decoder->sound_pending_time_s;
            U64 cut = (given_s > 0) ? (U64)(given_s * (F64)decoder->sound_rate + 0.5) : 0;
            if (cut >= decoder->sound_pending_count) {
               decoder->sound_pending_count = 0;
            } else {
               decoder->sound_pending_first += cut;
               decoder->sound_pending_count -= cut;
               decoder->sound_pending_time_s += (F64)cut / (F64)decoder->sound_rate;
               decoder->sound_skip_until_s = 0;
            }
         }
         continue;
      }
      if (error != AVERROR(EAGAIN) || decoder->sound_is_draining) {
         return 0; // the end, or it can't go on
      }
      if (_Video_NextPacket(decoder, 1)) {
         avcodec_send_packet(decoder->sound_codec, decoder->packet);
         av_packet_unref(decoder->packet);
      } else {
         decoder->sound_is_draining = 1;
         avcodec_send_packet(decoder->sound_codec, 0);
      }
   }

   U64 count = Min(frame_cap, decoder->sound_pending_count);
   MemoryCopy(samples, decoder->sound_pending + decoder->sound_pending_first * 2, count * 2 * sizeof(F32));
   *time_s_out = decoder->sound_pending_time_s;
   decoder->sound_pending_first += count;
   decoder->sound_pending_count -= count;
   decoder->sound_pending_time_s += (F64)count / (F64)decoder->sound_rate;
   decoder->sound_given_s = decoder->sound_pending_time_s;
   return count;
}

void
Video_DecoderSeek(Video_Decoder* decoder, F64 time_s) {
   decoder->last_time_s = time_s;
   decoder->skip_until_s = 0;
   decoder->sound_skip_until_s = 0;

   S64 ticks = decoder->start_ticks;
   if (decoder->seconds_per_tick > 0) {
      ticks += (S64)(time_s / decoder->seconds_per_tick);
   }

   // To the last frame that can be decoded on its own at or before the
   // time: what is between it and the time is decoded and thrown away by
   // the player. Some files can't be sought in: from the start is all that
   // is left.
   int error = -1;
   if (time_s > 0) {
      error = av_seek_frame(decoder->format, _Video_ClockStream(decoder), ticks, AVSEEK_FLAG_BACKWARD);
   }
   if (error < 0) {
      _Video_SeekToStart(decoder);
   } else {
      _Video_AfterSeek(decoder);
      decoder->seek_was_to_start = 0;
      decoder->sound_next_s = time_s;
   }
}
