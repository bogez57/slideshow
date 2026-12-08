////////////////////////////////
//~ bgz: Render, sokol on OpenGL (Linux)
//
// render_sokol.c with sokol's GL backend in place of D3D11, on a GLX context
// made for raddebugger's X11 window. Kept apart from the D3D11 file for now;
// what the two share can be pulled out once both draw the same.

DISABLE_CLANG_WARNINGS()
#define SOKOL_GFX_IMPL
#define SOKOL_LOG_IMPL
#define SOKOL_TRACE_HOOKS
#define SOKOL_GLCORE
// The render checks (BGZ_RENDER_DEBUG, build_config.h): sokol's validation and
// its glGetError after every call, through SOKOL_DEBUG. sokol turns that on by
// itself unless NDEBUG is defined, so a mode without the checks defines it for
// sokol's two headers.
#if BGZ_RENDER_DEBUG
#define SOKOL_DEBUG
#elif !defined(NDEBUG)
#define NDEBUG
#define BGZ_SOKOL_DEFINED_NDEBUG
#endif
#define SOKOL_ASSERT(condition) Assert(condition)
#include "third_party/sokol/sokol_gfx_2.h"
#include "third_party/sokol/sokol_log_2.h"
#ifdef BGZ_SOKOL_DEFINED_NDEBUG
#undef NDEBUG
#undef BGZ_SOKOL_DEFINED_NDEBUG
#endif
RESTORE_CLANG_WARNINGS()

#include <GL/glx.h>
#define R_GL_X_SET_INPUT_FOCUS 42 // X_SetInputFocus: X11/Xproto.h has it, but its B32 clashes with ours
#include <stdio.h> // snprintf / fputs, for _R_LogCallback

// The HLSL in render_sokol.mdesk, as GLSL 4.1: the same shapes, with GL's
// names. The present pass differs: a GL render target's first row is its
// bottom, so the stage image is read with v going up.
read_only global char _sokol_gl_ui_vs_src[] =
    "#version 410\n"
    "layout(location=0) in vec4 dst_rect_px;\n"
    "layout(location=1) in vec4 src_rect_px;\n"
    "layout(location=2) in vec4 color;\n"
    "layout(location=3) in vec4 corner_radii_px;\n"
    "layout(location=4) in vec4 style_params; // x: border_thickness_px, y: softness_px, z: omit_texture\n"
    "uniform ivec2 screen_resolution;\n"
    "uniform vec2  texture_t2d_size_px;\n"
    "out vec2       texcoord_pct;\n"
    "out vec4       tint;\n"
    "flat out float omit_texture;\n"
    "out vec2       rect_pos_px;\n"
    "flat out vec2  rect_size_px;\n"
    "flat out float border_thickness_px;\n"
    "out float      corner_radius_px;\n"
    "flat out float softness_px;\n"
    "void main() {\n"
    "   const vec2 vertices[4] = vec2[4](vec2(-1, -1), vec2(-1, +1), vec2(+1, -1), vec2(+1, +1));\n"
    "   vec2 top_left      = dst_rect_px.xy;\n"
    "   vec2 bottom_right  = dst_rect_px.zw;\n"
    "   vec2 dst_half_size = (bottom_right - top_left) * 0.5;\n"
    "   vec2 dst_center    = (bottom_right + top_left) * 0.5;\n"
    "   vec2 dst_pos       = vertices[gl_VertexID] * dst_half_size + dst_center;\n"
    "   gl_Position  = vec4(2.0 * dst_pos.x / float(screen_resolution.x) - 1.0, 1.0 - 2.0 * dst_pos.y / float(screen_resolution.y), 0.0, 1.0);\n"
    "   rect_pos_px  = dst_pos - top_left;\n"
    "   rect_size_px = bottom_right - top_left;\n"
    "   vec2 src_p0 = src_rect_px.xy;\n"
    "   vec2 src_p1 = src_rect_px.zw;\n"
    "   vec2 src_verts_px[4] = vec2[4](vec2(src_p0.x, src_p0.y), vec2(src_p0.x, src_p1.y), vec2(src_p1.x, src_p0.y), vec2(src_p1.x, src_p1.y));\n"
    "   texcoord_pct = (texture_t2d_size_px.x > 0.0 && texture_t2d_size_px.y > 0.0) ? src_verts_px[gl_VertexID] / texture_t2d_size_px : vec2(0.0);\n"
    "   tint                = color;\n"
    "   omit_texture        = style_params.z;\n"
    "   border_thickness_px = style_params.x;\n"
    "   softness_px         = style_params.y;\n"
    "   float corner_radii[4] = float[4](corner_radii_px.x, corner_radii_px.y, corner_radii_px.z, corner_radii_px.w);\n"
    "   corner_radius_px = corner_radii[gl_VertexID];\n"
    "}\n";

read_only global char _sokol_gl_ui_fs_src[] =
    "#version 410\n"
    "in vec2       texcoord_pct;\n"
    "in vec4       tint;\n"
    "flat in float omit_texture;\n"
    "in vec2       rect_pos_px;\n"
    "flat in vec2  rect_size_px;\n"
    "flat in float border_thickness_px;\n"
    "in float      corner_radius_px;\n"
    "flat in float softness_px;\n"
    "uniform sampler2D main_t2d;\n"
    "out vec4 frag_color;\n"
    "float rect_sdf(vec2 sample_pos, vec2 rect_half_size, float r) {\n"
    "   return length(max(abs(sample_pos) - rect_half_size + r, 0.0)) - r;\n"
    "}\n"
    "void main() {\n"
    "   float shape_alpha = 1.0;\n"
    "   if (corner_radius_px > 0.0 || softness_px > 0.0) {\n"
    "      float soft           = max(softness_px, 0.5);\n"
    "      vec2  half_size_px   = rect_size_px * 0.5;\n"
    "      vec2  sdf_sample_pos = rect_pos_px - half_size_px;\n"
    "      vec2  soft_half_size = half_size_px - vec2(soft * 2.0);\n"
    "      float border_t = 1.0;\n"
    "      if (border_thickness_px > 0.0) {\n"
    "         float border_s = rect_sdf(sdf_sample_pos, soft_half_size - border_thickness_px, max(corner_radius_px - border_thickness_px, 0.0));\n"
    "         border_t = smoothstep(0.0, 2.0 * soft, border_s);\n"
    "      }\n"
    "      if (border_t < 0.001) {\n"
    "         discard;\n"
    "      }\n"
    "      float corner_s = rect_sdf(sdf_sample_pos, soft_half_size, corner_radius_px);\n"
    "      float corner_t = 1.0 - smoothstep(0.0, 2.0 * soft, corner_s);\n"
    "      shape_alpha = corner_t * border_t;\n"
    "   }\n"
    "   else if (border_thickness_px > 0.0) {\n"
    "      vec2  to_far_edge   = rect_size_px - rect_pos_px;\n"
    "      float edge_distance = min(min(rect_pos_px.x, rect_pos_px.y), min(to_far_edge.x, to_far_edge.y));\n"
    "      if (edge_distance > border_thickness_px) {\n"
    "         discard;\n"
    "      }\n"
    "   }\n"
    "   vec4 albedo = vec4(1.0);\n"
    "   if (omit_texture < 1.0) {\n"
    "      albedo = texture(main_t2d, texcoord_pct);\n"
    "   }\n"
    "   frag_color = albedo * tint;\n"
    "   frag_color.a *= shape_alpha;\n"
    "}\n";

read_only global char _sokol_gl_test_vs_src[] =
    "#version 410\n"
    "layout(location=0) in vec2 top_left;\n"
    "layout(location=1) in vec2 bottom_right;\n"
    "layout(location=2) in vec2 uv_min;\n"
    "layout(location=3) in vec2 uv_max;\n"
    "layout(location=4) in vec4 color;\n"
    "uniform ivec2 screen_resolution;\n"
    "out vec2 uv;\n"
    "out vec4 tint;\n"
    "void main() {\n"
    "   const vec2 vertices[4] = vec2[4](vec2(-1, -1), vec2(-1, +1), vec2(+1, -1), vec2(+1, +1));\n"
    "   vec2 dst_half_size = (bottom_right - top_left) * 0.5;\n"
    "   vec2 dst_center    = (bottom_right + top_left) * 0.5;\n"
    "   vec2 dst_pos       = vertices[gl_VertexID] * dst_half_size + dst_center;\n"
    "   gl_Position = vec4(2.0 * dst_pos.x / float(screen_resolution.x) - 1.0, 1.0 - 2.0 * dst_pos.y / float(screen_resolution.y), 0.0, 1.0);\n"
    "   vec2 uvs[4] = vec2[4](vec2(uv_min.x, uv_max.y), uv_min, uv_max, vec2(uv_max.x, uv_min.y));\n"
    "   uv   = uvs[gl_VertexID];\n"
    "   tint = color;\n"
    "}\n";

read_only global char _sokol_gl_test_fs_src[] =
    "#version 410\n"
    "in vec2 uv;\n"
    "in vec4 tint;\n"
    "uniform sampler2D my_texture;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "   frag_color = texture(my_texture, uv);\n"
    "}\n";

read_only global char _sokol_gl_present_vs_src[] =
    "#version 410\n"
    "out vec2 uv;\n"
    "void main() {\n"
    "   const vec2 pos[4] = vec2[4](vec2(-1, -1), vec2(-1, +1), vec2(+1, -1), vec2(+1, +1));\n"
    "   gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);\n"
    "   uv          = pos[gl_VertexID] * 0.5 + 0.5;\n"
    "}\n";

read_only global char _sokol_gl_present_fs_src[] =
    "#version 410\n"
    "in vec2 uv;\n"
    "uniform sampler2D stage_t2d;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "   frag_color = texture(stage_t2d, uv);\n"
    "}\n";

typedef struct R_Sokol_GLState R_Sokol_GLState;
struct R_Sokol_GLState {
   Arena* arena;

   B32         vsync;
   Display*    display;
   GLXContext  context;
   Window      init_window; // unmapped: the context is current on it until a window is equipped
   Colormap    colormap;

   // vsync is set per window, by GLX_EXT_swap_control, else Mesa's (which
   // sets it for the window the context is current on). 0 when neither is there.
   void (*swap_interval_ext)(Display*, GLXDrawable, int);
   int (*swap_interval_mesa)(unsigned int);
};

// Forward declare
typedef struct R_Sokol_Tex2D  R_Sokol_Tex2D;
typedef struct R_Sokol_Buffer R_Sokol_Buffer;

typedef struct R_Sokol_State R_Sokol_State;
struct R_Sokol_State {
   Arena* arena;
   U32    platform_window_width;
   U32    platform_window_height;

   sg_pass_action clear_dark_grey;

   // Present pass
   sg_pipeline present_pipeline; // for final blit to screen at end of frame

   // Test pass
   sg_pipeline test_pipeline;
   R_Handle    test_rect_buffer;

   // UI pass
   sg_pipeline ui_pipeline;
   R_Handle    ui_rect_buffer;

   // Samplers
   sg_sampler linear_sampler;
   sg_sampler nearest_sampler;

   // Will default to this if user does not create a text atlas right away
   R_Handle dummy_texture;

   // free lists
   R_Sokol_Tex2D*  first_available_tex2d;
   R_Sokol_Buffer* first_available_buffer;
   R_Sokol_Tex2D*  first_pending_destroy_tex2d;
   R_Sokol_Buffer* first_pending_destory_buffer;

   // Every tex2d node ever taken from the arena, threaded through all_next:
   // the GL textures are ours, injected into sokol, so Core_R_Shutdown
   // deletes them itself.
   R_Sokol_Tex2D* first_tex2d;
};

// One per Core_R_WindowEquip, all drawn with the one context, made current on
// each in turn. Its R_Handle is a pointer to it.
typedef struct R_Sokol_Window R_Sokol_Window;
struct R_Sokol_Window {
   R_Sokol_Window* next; // _first_window's list while equipped, _free_window's after

   Window x_window;
   S32    swap_interval; // what it was last set to, -1 before it is set

   sg_swapchain sokol_swapchain;

   // rjf: staging buffer
   sg_image stage_image;            // image memory
   sg_view  stage_image_write_view; // description of write
   sg_view  stage_image_read_view;  // description of read

   // rjf: last state
   Vec2S32 last_resolution;

   // This window's frame as it is drawn. Only the pacing window's becomes
   // Core_R_LastFrameStats - see Core_R_WaitForFrame.
   R_FrameStats stats;
   U64          frame_end_us;
};

typedef struct R_Sokol_Tex2D R_Sokol_Tex2D;
struct R_Sokol_Tex2D {
   R_Sokol_Tex2D* next;     // free list, or pending destroy list
   R_Sokol_Tex2D* all_next; // see R_Sokol_State.first_tex2d
   U64            generation;
   R_ResourceKind kind;
   R_Tex2DFormat  format;
   Vec2S32        size;
   sg_image       sokol_image_handle;
   sg_view        sokol_image_view;
   GLuint         gl_texture;
   GLenum         gl_format; // what Core_R_FillTex2DRegion hands glTexSubImage2D
   GLenum         gl_type;
   U32            bytes_per_pixel;
};

typedef struct R_Sokol_Buffer R_Sokol_Buffer;
struct R_Sokol_Buffer {
   R_Sokol_Buffer* next;
   sg_buffer       sokol_buffer_handle;
   U64             generation;
   R_ResourceKind  kind;
   U64             size;
};

typedef struct R_Sokol_Uniforms {
   int     screen_resolution[2];
   Vec2F32 texture_t2d_size_px;
} R_Sokol_Uniforms;

// Globals
local_persist R_Sokol_State*   _sokol_state;
local_persist R_Sokol_GLState* _gl_state;
local_persist R_Sokol_Window*  _first_window; // every equipped window
local_persist R_Sokol_Window*  _free_window;
local_persist R_Sokol_Window*  _pacing_window; // the one the last Core_R_WaitForFrame named, 0 before any
local_persist Arena*           _frame_arena;
local_persist S64              _frame;
local_persist U64              _frame_begin_us; // the last Core_R_BeginFrame: where each window's build_ms counts from

// Frame stats: the last finished frame of the pacing window. See R_FrameStats.
local_persist R_FrameStats _frame_stats_last;

// Messages waiting for Core_R_TakeMessages. See R_MessageList.
#define R_MESSAGE_CAP 256
local_persist Arena*        _message_arena;
local_persist R_MessageList _messages;

// Not read_only: on Linux that is the .rodata section, which can't hold a
// pointer to itself in a shared library.
local_persist R_Sokol_Tex2D  r_sokol_tex2d_nil = {.next = &r_sokol_tex2d_nil};
local_persist R_Sokol_Buffer r_sokol_buffer_nil = {.next = &r_sokol_buffer_nil};

void _SokolTraceHookCallBack_BeginPass(const sg_pass* pass, void* user_data);
void _SokolTraceHookCallBack_EndPass();
void _SokolTraceHookCallBack_ApplyPipeline(sg_pipeline pip, void* user_data);

// Adds a message to _messages, or counts it again if the same one is already waiting.
static void _R_PushMessage(R_MessageLevel level, String8 tag, U32 id, String8 text, String8 file, U32 line) {
   if (_message_arena == 0) {
      _message_arena = arena_alloc();
   }

   for (R_Message* m = _messages.first; m != 0; m = m->next) {
      if (m->id == id && m->line == line && str8_match(m->tag, tag, 0) && str8_match(m->text, text, 0)) {
         m->count += 1;
         return;
      }
   }

   if (_messages.count >= R_MESSAGE_CAP) {
      _messages.dropped_count += 1;
      return;
   }

   R_Message* m   = push_array(_message_arena, R_Message, 1);
   m->level       = level;
   m->tag         = push_str8_copy(_message_arena, tag);
   m->id          = id;
   m->text        = push_str8_copy(_message_arena, text);
   m->file        = push_str8_copy(_message_arena, file);
   m->line        = line;
   m->frame_index = (U64)_frame;
   m->count       = 1;
   SLLQueuePush(_messages.first, _messages.last, m);
   _messages.count += 1;
}

void _R_LogCallback(const char* tag, uint32_t log_level, uint32_t log_item, const char* message, uint32_t line_nr, const char* filename, void* user_data) {
   (void)user_data;

   // sokol levels: 0=panic, 1=error, 2=warning, 3=info
   const char* lvl_str = (log_level == 0)   ? "panic"
                         : (log_level == 1) ? "error"
                         : (log_level == 2) ? "warning"
                                            : "info";

   R_MessageLevel level = log_level <= R_MessageLevel_Info ? (R_MessageLevel)log_level : R_MessageLevel_Info;
   _R_PushMessage(level, str8_lit("sokol"), log_item, str8_cstring(message ? (char*)message : ""),
                  str8_cstring(filename ? (char*)filename : ""), line_nr);

   char line_buf[1024];

   if (filename && filename[0]) {
      // file:line:, as compilers on Linux print it.
      snprintf(line_buf, sizeof(line_buf),
               "%s:%u: [%s][%s][id:%u]\n\t%s\n",
               filename, (unsigned)line_nr,
               tag ? tag : "sokol", lvl_str, (unsigned)log_item,
               message ? message : "");
   }
   else {
      snprintf(line_buf, sizeof(line_buf),
               "[%s][%s][id:%u][line:%u]\n\t%s\n",
               tag ? tag : "sokol", lvl_str, (unsigned)log_item, (unsigned)line_nr,
               message ? message : "");
   }

   // stderr rather than stdout, so renderer complaints do not interleave with
   // the frame log. Flushed because the next two lines may end the process.
   fputs(line_buf, stderr);
   fflush(stderr);

   if (log_level == 0) {
      Trap();
      abort_self(1);
   }
}

R_Sokol_Tex2D* Core_R_Sokol_Tex2DFromHandle(R_Handle handle) {
   R_Sokol_Tex2D* texture = (R_Sokol_Tex2D*)handle.u64[0];
   if (texture == 0) {
      texture = &r_sokol_tex2d_nil;
   }
   return texture;
}

R_Handle Core_R_Sokol_HandleFromTex2D(R_Sokol_Tex2D* texture) {
   R_Handle handle = {0};
   handle.u64[0] = (U64)texture;
   return handle;
}

R_Sokol_Buffer* Core_R_Sokol_BufferFromHandle(R_Handle handle) {
   R_Sokol_Buffer* buffer = (R_Sokol_Buffer*)handle.u64[0];
   if (buffer == 0) {
      buffer = &r_sokol_buffer_nil;
   }
   return buffer;
}

R_Handle Core_R_Sokol_HandleFromBuffer(R_Sokol_Buffer* buffer) {
   R_Handle handle = {0};
   handle.u64[0] = (U64)buffer;
   return handle;
}

static void _R_GLFatal(char* what) {
   char buffer[256] = {0};
   raddbg_snprintf(buffer, sizeof(buffer), "%s The process is terminating.", what);
   sh_message(1, str8_lit("Fatal Error"), str8_cstring(buffer));
   abort_self(1);
}

// One shader: a vertex and a fragment function, its uniforms, and one
// texture with its sampler.
static sg_shader _R_GLMakeShader(char* vs, char* fs, char* texture_name, U32 uniform_count) {
   sg_shader_desc desc = {0};
   desc.vertex_func.source = vs;
   desc.fragment_func.source = fs;
   // R_Sokol_Uniforms, or the first uniform_count of its members.
   if (uniform_count > 0) {
      desc.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
      desc.uniform_blocks[0].size = sizeof(((R_Sokol_Uniforms*)0)->screen_resolution);
      desc.uniform_blocks[0].glsl_uniforms[0] = (sg_glsl_shader_uniform){.type = SG_UNIFORMTYPE_INT2, .glsl_name = "screen_resolution"};
   }
   if (uniform_count > 1) {
      desc.uniform_blocks[0].size = sizeof(R_Sokol_Uniforms);
      desc.uniform_blocks[0].glsl_uniforms[1] = (sg_glsl_shader_uniform){.type = SG_UNIFORMTYPE_FLOAT2, .glsl_name = "texture_t2d_size_px"};
   }
   desc.views[0] = (sg_shader_view){.texture = {.stage = SG_SHADERSTAGE_FRAGMENT}};
   desc.samplers[0] = (sg_shader_sampler){.stage = SG_SHADERSTAGE_FRAGMENT, .sampler_type = SG_SAMPLERTYPE_FILTERING};
   desc.texture_sampler_pairs[0] = (sg_shader_texture_sampler_pair){
       .stage = SG_SHADERSTAGE_FRAGMENT,
       .view_slot = 0,
       .sampler_slot = 0,
       .glsl_name = texture_name,
   };
   return sg_make_shader(&desc);
}

// X errors go to Xlib's handler, which prints them and ends the process,
// but for one: raddebugger's wm_window_focus sets the focus on a window a
// window manager has not mapped yet (WSLg's maps it a moment after it is
// shown), which is BadMatch. The window manager focuses it when it maps it.
local_persist int (*_r_gl_x_error_handler_next)(Display*, XErrorEvent*);

static int _R_GLXErrorHandler(Display* display, XErrorEvent* event) {
   int result = 0;
   if (!(event->error_code == BadMatch && event->request_code == R_GL_X_SET_INPUT_FOCUS)) {
      result = _r_gl_x_error_handler_next(display, event);
   }
   return result;
}

void Core_R_Init(CmdLine* cmdline) {
   UnusedVariable(cmdline);
   Arena* arena = arena_alloc();
   _gl_state = push_array(arena, R_Sokol_GLState, 1);
   _gl_state->arena = arena;

   Arena* s_arena = arena_alloc();
   _sokol_state = push_array(s_arena, R_Sokol_State, 1);
   _sokol_state->arena = s_arena;

   _frame_arena = arena_alloc();
   _frame = 0;
   _gl_state->vsync = 1;

   //- The GLX config, and the X visual raddebugger's window manager makes
   // every window with from here on (it leaves the choice to the renderer).
   // 24 bits, not 32: a 32 bit visual has alpha and composites see-through.
   Display* display = lnx_wm_state->display;
   _gl_state->display = display;
   if (display == 0) {
      _R_GLFatal("No X display.");
   }

   int fb_attribs[] = {
       GLX_X_RENDERABLE, True,
       GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT,
       GLX_RENDER_TYPE, GLX_RGBA_BIT,
       GLX_X_VISUAL_TYPE, GLX_TRUE_COLOR,
       GLX_RED_SIZE, 8,
       GLX_GREEN_SIZE, 8,
       GLX_BLUE_SIZE, 8,
       GLX_DOUBLEBUFFER, True,
       None,
   };
   int          config_count = 0;
   GLXFBConfig* configs      = glXChooseFBConfig(display, DefaultScreen(display), fb_attribs, &config_count);
   GLXFBConfig  config       = 0;
   XVisualInfo* visual_info  = 0;
   for (int i = 0; i < config_count && config == 0; i += 1) {
      XVisualInfo* vi = glXGetVisualFromFBConfig(display, configs[i]);
      if (vi != 0 && vi->depth == 24) {
         config      = configs[i];
         visual_info = vi;
      }
      else if (vi != 0) {
         XFree(vi);
      }
   }
   if (configs != 0) {
      XFree(configs);
   }
   if (config == 0) {
      _R_GLFatal("No OpenGL config with a 24 bit visual.");
   }

   _r_gl_x_error_handler_next = XSetErrorHandler(_R_GLXErrorHandler);

   Window root = XDefaultRootWindow(display);
   _gl_state->colormap = XCreateColormap(display, root, visual_info->visual, AllocNone);
   lnx_wm_state->window_visual = visual_info->visual;
   lnx_wm_state->window_depth = visual_info->depth;
   lnx_wm_state->window_colormap = _gl_state->colormap;

   //- An OpenGL 4.3 core context: sokol's GL backend needs 4.1, and its
   // texture views (glTextureView) 4.3.
   typedef GLXContext CreateContextAttribsFunction(Display*, GLXFBConfig, GLXContext, Bool, const int*);
   CreateContextAttribsFunction* create_context = (CreateContextAttribsFunction*)glXGetProcAddressARB((const GLubyte*)"glXCreateContextAttribsARB");
   int context_attribs[] = {
       GLX_CONTEXT_MAJOR_VERSION_ARB, 4,
       GLX_CONTEXT_MINOR_VERSION_ARB, 3,
       GLX_CONTEXT_PROFILE_MASK_ARB, GLX_CONTEXT_CORE_PROFILE_BIT_ARB,
       None,
   };
   if (create_context != 0) {
      _gl_state->context = create_context(display, config, 0, True, context_attribs);
   }
   if (_gl_state->context == 0) {
      _R_GLFatal("OpenGL 4.3 is needed, and this system's driver does not have it.");
   }

   // Current on a window of its own until Core_R_WindowEquip: sokol needs a
   // current context to set up, and the editor's window does not exist yet.
   XSetWindowAttributes window_attribs = {0};
   window_attribs.colormap = _gl_state->colormap;
   _gl_state->init_window = XCreateWindow(display, root, 0, 0, 1, 1, 0, visual_info->depth, InputOutput, visual_info->visual, CWColormap, &window_attribs);
   glXMakeCurrent(display, _gl_state->init_window, _gl_state->context);
   XFree(visual_info);

   { // Init sokol stuff
      sg_setup(&(sg_desc){
          .environment = (sg_environment){
              .defaults = {
                  .color_format = SG_PIXELFORMAT_RGBA8,
                  .sample_count = 1,
                  .depth_format = SG_PIXELFORMAT_NONE},
          },
          .logger.func = _R_LogCallback});

      _sokol_state->clear_dark_grey = (sg_pass_action){
          .colors[0] = {
              .load_action = SG_LOADACTION_CLEAR,
              .clear_value = {0.2f, 0.2f, 0.2f, 1.0f}},
      };
   }

   { // Create hooks for debugging
      sg_trace_hooks hooks;
      MemoryZero(&hooks, sizeof(hooks));
      hooks.user_data = (R_Sokol_State*)_sokol_state;
      hooks.begin_pass = _SokolTraceHookCallBack_BeginPass;
      hooks.apply_pipeline = _SokolTraceHookCallBack_ApplyPipeline;
      hooks.end_pass = _SokolTraceHookCallBack_EndPass;

      sg_install_trace_hooks(&hooks);
   }

   { // Create pipelines
      sg_blend_state alpha_blend = {.enabled = 1, .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA, .dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, .op_rgb = SG_BLENDOP_ADD, .src_factor_alpha = SG_BLENDFACTOR_ONE, .dst_factor_alpha = SG_BLENDFACTOR_ZERO, .op_alpha = SG_BLENDOP_ADD};

      // UI: one rect per instance, R_Rect2DInst
      _sokol_state->ui_pipeline = sg_make_pipeline(&(sg_pipeline_desc){
          .layout = {
              .attrs = {
                  [0].format = SG_VERTEXFORMAT_FLOAT4, // dst_rect_px
                  [1].format = SG_VERTEXFORMAT_FLOAT4, // src_rect_px
                  [2].format = SG_VERTEXFORMAT_FLOAT4, // color
                  [3].format = SG_VERTEXFORMAT_FLOAT4, // corner_radii_px
                  [4].format = SG_VERTEXFORMAT_FLOAT4, // style_params
              },
              .buffers[0] = {
                  .step_func = SG_VERTEXSTEP_PER_INSTANCE,
                  .step_rate = 1,
                  .stride = sizeof(R_Rect2DInst),
              }},
          .index_type = SG_INDEXTYPE_NONE,
          .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
          .colors[0] = {.blend = alpha_blend},
          .shader = _R_GLMakeShader(_sokol_gl_ui_vs_src, _sokol_gl_ui_fs_src, "main_t2d", 2),
      });
      _sokol_state->ui_rect_buffer = Core_R_BufferAlloc(R_ResourceKind_Dynamic, MB(30) /*cap*/, 0);

      // Test
      _sokol_state->test_pipeline = sg_make_pipeline(&(sg_pipeline_desc){
          .layout = {
              .attrs = {
                  [0].format = SG_VERTEXFORMAT_FLOAT2, // top_left
                  [1].format = SG_VERTEXFORMAT_FLOAT2, // bottom_right
                  [2].format = SG_VERTEXFORMAT_FLOAT2, // uv_min
                  [3].format = SG_VERTEXFORMAT_FLOAT2, // uv_max
                  [4].format = SG_VERTEXFORMAT_FLOAT4  // color
              },
              .buffers[0] = {.step_func = SG_VERTEXSTEP_PER_INSTANCE, .step_rate = 1}},
          .index_type = SG_INDEXTYPE_NONE,
          .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
          .colors[0] = {.blend = alpha_blend},
          .shader = _R_GLMakeShader(_sokol_gl_test_vs_src, _sokol_gl_test_fs_src, "my_texture", 1),
      });
      uint32_t white_pixel = 0xFFFFFFFF;
      _sokol_state->test_rect_buffer = Core_R_BufferAlloc(R_ResourceKind_Dynamic, MB(2) /*cap*/, 0);
      _sokol_state->dummy_texture = Core_R_Tex2DAlloc(R_ResourceKind_Static, v2s32(1, 1), R_Tex2DFormat_RGBA8, &white_pixel);

      // Present: the stage image onto the window
      _sokol_state->present_pipeline = sg_make_pipeline(&(sg_pipeline_desc){
          .shader = _R_GLMakeShader(_sokol_gl_present_vs_src, _sokol_gl_present_fs_src, "stage_t2d", 0),
          .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
          .index_type = SG_INDEXTYPE_NONE,
          .layout = {0}, // no vertex attributes (gl_VertexID)
          .colors[0].blend.enabled = false,
      });

      _sokol_state->linear_sampler = sg_make_sampler(&(sg_sampler_desc){
          .min_filter = SG_FILTER_LINEAR,
          .mag_filter = SG_FILTER_LINEAR,
          .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
          .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
      });
      _sokol_state->nearest_sampler = sg_make_sampler(&(sg_sampler_desc){
          .min_filter = SG_FILTER_NEAREST,
          .mag_filter = SG_FILTER_NEAREST,
          .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
          .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
      });
   }
}

static R_Sokol_Window* _R_Sokol_WindowFromHandle(R_Handle handle) {
   return (R_Sokol_Window*)handle.u64[0];
}

R_Handle Core_R_WindowEquip(WM_Window window) {
   R_Handle res = {0};

   LNX_WM_Window*  lnx_window = (LNX_WM_Window*)window.u64[0];
   R_Sokol_Window* r_window   = _free_window;
   if (r_window != 0) {
      _free_window = r_window->next;
      MemoryZeroStruct(r_window);
   }
   else {
      r_window = push_array(_sokol_state->arena, R_Sokol_Window, 1);
   }
   r_window->x_window      = lnx_window->window;
   r_window->swap_interval = -1;
   r_window->next          = _first_window;
   _first_window           = r_window;
   res.u64[0]              = (U64)r_window;

   glXMakeCurrent(_gl_state->display, r_window->x_window, _gl_state->context);

   // vsync: GLX_EXT_swap_control, else Mesa's. Set per window as it is
   // presented - see Core_R_WindowEndFrame.
   if (_gl_state->swap_interval_ext == 0 && _gl_state->swap_interval_mesa == 0) {
      typedef void SwapIntervalEXTFunction(Display*, GLXDrawable, int);
      typedef int  SwapIntervalMESAFunction(unsigned int);
      SwapIntervalEXTFunction*  swap_interval_ext  = (SwapIntervalEXTFunction*)glXGetProcAddressARB((const GLubyte*)"glXSwapIntervalEXT");
      SwapIntervalMESAFunction* swap_interval_mesa = (SwapIntervalMESAFunction*)glXGetProcAddressARB((const GLubyte*)"glXSwapIntervalMESA");
      const char*               extensions         = glXQueryExtensionsString(_gl_state->display, DefaultScreen(_gl_state->display));
      if (swap_interval_ext != 0 && extensions != 0 && strstr(extensions, "GLX_EXT_swap_control") != 0) {
         _gl_state->swap_interval_ext = swap_interval_ext;
      }
      else if (swap_interval_mesa != 0 && extensions != 0 && strstr(extensions, "GLX_MESA_swap_control") != 0) {
         _gl_state->swap_interval_mesa = swap_interval_mesa;
      }
   }

   Rng2F32 client_rect = wm_client_rect_from_window(window);
   r_window->sokol_swapchain = (sg_swapchain){
       .width = (int)(client_rect.x1 - client_rect.x0),
       .height = (int)(client_rect.y1 - client_rect.y0),
       .sample_count = 1,
       .color_format = SG_PIXELFORMAT_RGBA8,
       .gl = {.framebuffer = 0},
   };

   return res;
}

// Before the window itself is closed: the context may be current on it.
void Core_R_WindowUnequip(WM_Window window, R_Handle window_equip) {
   UnusedVariable(window);
   R_Sokol_Window* r_window = _R_Sokol_WindowFromHandle(window_equip);
   if (r_window == 0) {
      return;
   }

   if (r_window->stage_image_write_view.id)
      sg_destroy_view(r_window->stage_image_write_view);
   if (r_window->stage_image_read_view.id)
      sg_destroy_view(r_window->stage_image_read_view);
   if (r_window->stage_image.id)
      sg_destroy_image(r_window->stage_image);

   if (glXGetCurrentDrawable() == r_window->x_window) {
      glXMakeCurrent(_gl_state->display, _gl_state->init_window, _gl_state->context);
   }

   for (R_Sokol_Window** w = &_first_window; *w != 0; w = &(*w)->next) {
      if (*w == r_window) {
         *w = r_window->next;
         break;
      }
   }
   if (_pacing_window == r_window) {
      _pacing_window = 0;
   }
   r_window->next = _free_window;
   _free_window   = r_window;
}

sg_pixel_format _R_Tex2DFormatToSokolPixelFormat(R_Tex2DFormat fmt) {
   switch (fmt) {
   case R_Tex2DFormat_R8:
      return SG_PIXELFORMAT_R8;
   case R_Tex2DFormat_RG8:
      return SG_PIXELFORMAT_RG8;
   case R_Tex2DFormat_RGBA8:
      return SG_PIXELFORMAT_RGBA8;
   case R_Tex2DFormat_BGRA8:
      return SG_PIXELFORMAT_RGBA8; // GL keeps it as RGBA8; only the upload is BGRA

   case R_Tex2DFormat_R16:
      return SG_PIXELFORMAT_R16; // UNORM
   case R_Tex2DFormat_RGBA16:
      return SG_PIXELFORMAT_RGBA16; // UNORM

   case R_Tex2DFormat_R32:
      return SG_PIXELFORMAT_R32F; // float
   case R_Tex2DFormat_RG32:
      return SG_PIXELFORMAT_RG32F; // float
   case R_Tex2DFormat_RGBA32:
      return SG_PIXELFORMAT_RGBA32F; // float

   default:
      return SG_PIXELFORMAT_RGBA8;
   }
}

R_Handle Core_R_Tex2DAlloc(R_ResourceKind kind, Vec2S32 size, R_Tex2DFormat format, void* data) {
   // Allocate texture
   R_Sokol_Tex2D* texture = 0;
   texture = _sokol_state->first_available_tex2d;
   if (texture == 0) {
      texture = push_array(_sokol_state->arena, R_Sokol_Tex2D, 1);

      // New node, so put it on the registry. Reused nodes are already there.
      texture->all_next = _sokol_state->first_tex2d;
      _sokol_state->first_tex2d = texture;
   }
   else {
      U64            gen = texture->generation;
      R_Sokol_Tex2D* all_next = texture->all_next;
      SLLStackPop(_sokol_state->first_available_tex2d);
      MemoryZeroStruct(texture);
      texture->generation = gen;
      texture->all_next = all_next;
   }
   texture->generation += 1;

   GLenum internal_format = GL_RGBA8;
   GLenum gl_format       = GL_RGBA;
   GLenum gl_type         = GL_UNSIGNED_BYTE;
   U32    bytes_per_pixel = 4;
   switch (format) {
   default: break;
   case R_Tex2DFormat_R8:     internal_format = GL_R8;      gl_format = GL_RED;  gl_type = GL_UNSIGNED_BYTE;  bytes_per_pixel = 1;  break;
   case R_Tex2DFormat_RG8:    internal_format = GL_RG8;     gl_format = GL_RG;   gl_type = GL_UNSIGNED_BYTE;  bytes_per_pixel = 2;  break;
   case R_Tex2DFormat_RGBA8:  internal_format = GL_RGBA8;   gl_format = GL_RGBA; gl_type = GL_UNSIGNED_BYTE;  bytes_per_pixel = 4;  break;
   case R_Tex2DFormat_BGRA8:  internal_format = GL_RGBA8;   gl_format = GL_BGRA; gl_type = GL_UNSIGNED_BYTE;  bytes_per_pixel = 4;  break;
   case R_Tex2DFormat_R16:    internal_format = GL_R16;     gl_format = GL_RED;  gl_type = GL_UNSIGNED_SHORT; bytes_per_pixel = 2;  break;
   case R_Tex2DFormat_RGBA16: internal_format = GL_RGBA16;  gl_format = GL_RGBA; gl_type = GL_UNSIGNED_SHORT; bytes_per_pixel = 8;  break;
   case R_Tex2DFormat_R32:    internal_format = GL_R32F;    gl_format = GL_RED;  gl_type = GL_FLOAT;          bytes_per_pixel = 4;  break;
   case R_Tex2DFormat_RG32:   internal_format = GL_RG32F;   gl_format = GL_RG;   gl_type = GL_FLOAT;          bytes_per_pixel = 8;  break;
   case R_Tex2DFormat_RGBA32: internal_format = GL_RGBA32F; gl_format = GL_RGBA; gl_type = GL_FLOAT;          bytes_per_pixel = 16; break;
   }
   if (kind == R_ResourceKind_Static) {
      Assert(data != 0); // Static texture must have inital data provided
   }

   // Our own GL texture, injected into sokol, as the D3D11 file does: sokol
   // has no way to update part of a texture, and Core_R_FillTex2DRegion needs one.
   glGenTextures(1, &texture->gl_texture);
   glBindTexture(GL_TEXTURE_2D, texture->gl_texture);
   glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
   glTexStorage2D(GL_TEXTURE_2D, 1, internal_format, size.x, size.y); // immutable: sokol makes a texture view of it
   if (data != 0) {
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, size.x, size.y, gl_format, gl_type, data);
   }
   glBindTexture(GL_TEXTURE_2D, 0);
   sg_reset_state_cache(); // the binding above was behind sokol's back

   sg_image_desc sokol_tex_desc;
   MemoryZero(&sokol_tex_desc, sizeof(sokol_tex_desc));
   sokol_tex_desc = sg_query_image_defaults(&sokol_tex_desc);
   sokol_tex_desc.type = SG_IMAGETYPE_2D;
   sokol_tex_desc.width = size.x;
   sokol_tex_desc.height = size.y;
   sokol_tex_desc.num_mipmaps = 1;
   sokol_tex_desc.pixel_format = _R_Tex2DFormatToSokolPixelFormat(format);
   sokol_tex_desc.usage = (sg_image_usage){.immutable = true}; // treated as externally updated
   sokol_tex_desc.gl_textures[0] = texture->gl_texture;
   sokol_tex_desc.gl_texture_target = GL_TEXTURE_2D;
   texture->sokol_image_handle = sg_make_image(&sokol_tex_desc);

   texture->sokol_image_view = sg_make_view(&(sg_view_desc){
       .texture = {
           .image = texture->sokol_image_handle,
           .mip_levels = {.base = 0, .count = 1},
           .slices = {.base = 0, .count = 1},
       },
   });

   texture->kind = kind;
   texture->size = size;
   texture->format = format;
   texture->gl_format = gl_format;
   texture->gl_type = gl_type;
   texture->bytes_per_pixel = bytes_per_pixel;

   R_Handle res = Core_R_Sokol_HandleFromTex2D(texture);
   return res;
}

void Core_R_Tex2DRelease(R_Handle handle) {
   R_Sokol_Tex2D* texture = Core_R_Sokol_Tex2DFromHandle(handle);
   if (texture != &r_sokol_tex2d_nil) {
      SLLStackPush(_sokol_state->first_pending_destroy_tex2d, texture);
   }
}

void Core_R_FillTex2DRegion(R_Handle r_tex_handle, Rng2S32 subrect, void* data) {
   Assert((subrect.x1 - subrect.x0) > 0 && (subrect.y1 - subrect.y0) > 0);

   R_Sokol_Tex2D* texture = Core_R_Sokol_Tex2DFromHandle(r_tex_handle);
   Assert(texture->kind == R_ResourceKind_Dynamic); // only dynamic textures can update regions

   Vec2S32 dim = v2s32(subrect.x1 - subrect.x0, subrect.y1 - subrect.y0);
   glBindTexture(GL_TEXTURE_2D, texture->gl_texture);
   glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
   glTexSubImage2D(GL_TEXTURE_2D, 0, subrect.x0, subrect.y0, dim.x, dim.y, texture->gl_format, texture->gl_type, data);
   glBindTexture(GL_TEXTURE_2D, 0);
   sg_reset_state_cache();
}

R_Handle Core_R_BufferAlloc(R_ResourceKind kind, U64 size, void* data) {
   Assert(size);

   // Allocate buffer for tracking
   R_Sokol_Buffer* buffer = 0;
   buffer = _sokol_state->first_available_buffer;
   if (buffer == 0) {
      buffer = push_array(_sokol_state->arena, R_Sokol_Buffer, 1);
   }
   else {
      U64 gen = buffer->generation;
      SLLStackPop(_sokol_state->first_available_buffer);
      MemoryZeroStruct(buffer);
      buffer->generation = gen;
   }
   buffer->generation += 1;

   // Allocate and init sokol buffer
   sg_buffer buf = sg_alloc_buffer();
   {
      sg_buffer_desc desc = {0};
      desc.usage.vertex_buffer = true;

      switch (kind) {
      case R_ResourceKind_Static: {
         Assert(data);
         desc.usage.immutable = true;
         desc.data = (sg_range){.ptr = data, .size = (size_t)size};
      } break;

      case R_ResourceKind_Dynamic: {
         // If you update this buffer frequently (every frame), consider STREAM.
         desc.usage.dynamic_update = true;
         desc.size = (size_t)size; // capacity
         if (data) {
            desc.data = (sg_range){.ptr = data, .size = (size_t)size};
         }
      } break;

      case R_ResourceKind_Stream: {
         desc.usage.stream_update = true;
         desc.size = (size_t)size; // capacity
         if (data) {
            desc.data = (sg_range){.ptr = data, .size = (size_t)size};
         }
      } break;

      default:
         InvalidPath;
      }

      sg_init_buffer(buf, &desc);
   }

   buffer->kind = kind;
   buffer->size = size;
   buffer->sokol_buffer_handle = buf;

   R_Handle res = Core_R_Sokol_HandleFromBuffer(buffer);
   return res;
}

void Core_R_BufferRelease(R_Handle handle) {
   R_Sokol_Buffer* buffer = Core_R_Sokol_BufferFromHandle(handle);

   if (buffer != &r_sokol_buffer_nil) {
      SLLStackPush(_sokol_state->first_pending_destory_buffer, buffer);
   }
}

void Core_R_BeginFrame(void) {
   _frame_begin_us = now_time_us();
}

// D3D11 waits on the swap chain here; glXSwapBuffers does the waiting for
// vsync instead, after the frame is built. This only names the pacing window:
// the one presented with vsync (Core_R_WindowEndFrame), whose frame is
// Core_R_LastFrameStats'.
void Core_R_WaitForFrame(R_Handle window_equip) {
   _pacing_window = _R_Sokol_WindowFromHandle(window_equip);
}

void Core_R_EndFrame(void) {
   for (R_Sokol_Tex2D *tex = _sokol_state->first_pending_destroy_tex2d, *next = 0; tex != 0; tex = next) {
      next = tex->next;

      if (tex->sokol_image_handle.id) {
         sg_destroy_view(tex->sokol_image_view);
         sg_destroy_image(tex->sokol_image_handle);
      }
      if (tex->gl_texture != 0) {
         glDeleteTextures(1, &tex->gl_texture);
      }
      tex->gl_texture = 0;
      tex->sokol_image_handle.id = 0;
      tex->sokol_image_view.id = 0;
      tex->generation += 1;
      SLLStackPush(_sokol_state->first_available_tex2d, tex);
   }

   for (R_Sokol_Buffer *buf = _sokol_state->first_pending_destory_buffer, *next = 0; buf != 0; buf = next) {
      next = buf->next;
      if (buf->sokol_buffer_handle.id != 0) {
         sg_destroy_buffer(buf->sokol_buffer_handle);
      }
      buf->generation += 1;
      SLLStackPush(_sokol_state->first_available_buffer, buf);
   }

   _sokol_state->first_pending_destroy_tex2d = 0;
   _sokol_state->first_pending_destory_buffer = 0;

   // Here, once a frame, not per window: a frame may draw several.
   arena_clear(_frame_arena);
   ++_frame;
}

// The stage image, made again when the window's size changes, and the pass
// that draws into it.
void Core_R_WindowBeginFrame(WM_Window window, R_Handle window_equip) {
   R_Sokol_Window* r_window = _R_Sokol_WindowFromHandle(window_equip);

   // The one context draws every window.
   if (glXGetCurrentDrawable() != r_window->x_window) {
      glXMakeCurrent(_gl_state->display, r_window->x_window, _gl_state->context);
   }

   //- rjf: get resolution
   Rng2F32 client_rect = wm_client_rect_from_window(window);
   Vec2S32 screen_res = {{(S32)(client_rect.x1 - client_rect.x0), (S32)(client_rect.y1 - client_rect.y0)}};
   screen_res.x = Max(screen_res.x, 1);
   screen_res.y = Max(screen_res.y, 1);

   MemoryZeroStruct(&r_window->stats);
   r_window->stats.frame_index = (U64)_frame;
   r_window->stats.window_size = screen_res;

   //- rjf: check for resolution change and if so resize
   B32 resize_done = 0;
   if (r_window->last_resolution.x != screen_res.x || r_window->last_resolution.y != screen_res.y) {
      resize_done = 1;
      r_window->last_resolution = screen_res;

      if (r_window->stage_image_write_view.id)
         sg_destroy_view(r_window->stage_image_write_view);
      if (r_window->stage_image_read_view.id)
         sg_destroy_view(r_window->stage_image_read_view);
      if (r_window->stage_image.id)
         sg_destroy_image(r_window->stage_image);

      r_window->stage_image = sg_make_image(&(sg_image_desc){
          .type = SG_IMAGETYPE_2D,
          .usage = {
              .color_attachment = true,
          },
          .width = screen_res.x,
          .height = screen_res.y,
          .pixel_format = SG_PIXELFORMAT_RGBA8,
          .sample_count = 1,
      });
      r_window->stage_image_write_view = sg_make_view(&(sg_view_desc){
          .color_attachment = {
              .image = r_window->stage_image,
              .mip_level = 0,
              .slice = 0,
          },
      });
      r_window->stage_image_read_view = sg_make_view(&(sg_view_desc){
          .texture = {
              .image = r_window->stage_image,
          },
      });

      r_window->sokol_swapchain.width = screen_res.x;
      r_window->sokol_swapchain.height = screen_res.y;
   }

   r_window->stats.resized = resize_done;

   sg_begin_pass(&(sg_pass){.action = _sokol_state->clear_dark_grey,
                            .attachments = {.colors[0] = r_window->stage_image_write_view}});
};

void Core_R_WindowEndFrame(WM_Window window, R_Handle window_equip) {
   UnusedVariable(window);
   R_Sokol_Window* r_window = _R_Sokol_WindowFromHandle(window_equip);
   sg_end_pass();

   { // Final pass to the window
      sg_begin_pass(&(sg_pass){
          .action = (sg_pass_action){
              .colors[0] = {
                  .load_action = SG_LOADACTION_DONTCARE}},
          .swapchain = r_window->sokol_swapchain,
      });

      sg_apply_pipeline(_sokol_state->present_pipeline);

      sg_bindings bind = {0};
      bind.views[0] = r_window->stage_image_read_view;
      bind.samplers[0] = _sokol_state->linear_sampler;
      sg_apply_bindings(&bind);

      sg_draw(0, 4, 1);
      r_window->stats.draw_count += 1;

      sg_end_pass();
   }

   sg_commit();

   // Only the pacing window waits for vsync, so a second window does not
   // add a wait of its own to every frame.
   B32 pacing        = (_pacing_window == 0 || _pacing_window == r_window);
   S32 swap_interval = (_gl_state->vsync && pacing) ? 1 : 0;
   if (swap_interval != r_window->swap_interval) {
      r_window->swap_interval = swap_interval;
      if (_gl_state->swap_interval_ext != 0) {
         _gl_state->swap_interval_ext(_gl_state->display, r_window->x_window, swap_interval);
      }
      else if (_gl_state->swap_interval_mesa != 0) {
         _gl_state->swap_interval_mesa((unsigned int)swap_interval);
      }
   }

   U64 present_begin_us = now_time_us();
   glXSwapBuffers(_gl_state->display, r_window->x_window);

   U64 end_us = now_time_us();
   r_window->stats.build_ms   = (F32)(present_begin_us - _frame_begin_us) / 1000.f;
   r_window->stats.present_ms = (F32)(end_us - present_begin_us) / 1000.f;
   r_window->stats.frame_ms   = r_window->frame_end_us != 0 ? (F32)(end_us - r_window->frame_end_us) / 1000.f : 0;
   r_window->frame_end_us     = end_us;
   if (pacing) {
      _frame_stats_last = r_window->stats;
   }
}

void Core_R_WindowSubmit(WM_Window window, R_Handle window_equip, R_PassList* passes) {
   R_FrameStats* stats = &_R_Sokol_WindowFromHandle(window_equip)->stats;
   for (R_PassNode* pass_n = passes->first; pass_n != 0; pass_n = pass_n->next) {
      R_Pass* pass = &pass_n->v;
      stats->pass_count += 1;

      switch (pass->kind) {
      default: {
         InvalidPath;
      }

      case R_PassKind_Test: {
         R_PassParams_Test* params = pass->params_test;

         sg_apply_pipeline(_sokol_state->test_pipeline);
         R_Sokol_Tex2D* texture = Core_R_Sokol_Tex2DFromHandle(params->texture);

         // If user didn't pass texture then fallback to dummy texture
         if (texture == &r_sokol_tex2d_nil) {
            texture = Core_R_Sokol_Tex2DFromHandle(_sokol_state->dummy_texture);
         }

         R_Sokol_Buffer* test_buffer = Core_R_Sokol_BufferFromHandle(_sokol_state->test_rect_buffer);
         sg_update_buffer((sg_buffer){.id = test_buffer->sokol_buffer_handle.id}, &(sg_range){params->rects.v, (U64)params->rects.byte_count});

         sg_bindings bind = {
             .vertex_buffers[0] = test_buffer->sokol_buffer_handle,
             .views[0] = texture->sokol_image_view,
             .samplers[0] = _sokol_state->linear_sampler};
         sg_apply_bindings(&bind);

         Rng2F32          client_rect = wm_client_rect_from_window(window);
         R_Sokol_Uniforms uniforms = (R_Sokol_Uniforms){.screen_resolution = {(int)(client_rect.max.x - client_rect.min.x), (int)(client_rect.max.y - client_rect.min.y)}};
         sg_apply_uniforms(0, &(sg_range){&uniforms, sizeof(uniforms.screen_resolution)}); // its shader has only this one

         sg_draw(0, 4, params->num_rects /*instances*/); // Since indexed rendering middle param asks for number of indices used. See sokol and search 'elements' for detail on draw call
         stats->draw_count += 1;
         stats->rect_count += (U64)params->num_rects;
         stats->upload_bytes += params->rects.byte_count;
      } break;

      case R_PassKind_UI: {
         R_PassParams_UI*    params = pass->params_ui;
         R_BatchGroup2DList* rect_batch_groups = &params->rects;

         Temp scratch = scratch_begin(0, 0);

         sg_apply_pipeline(_sokol_state->ui_pipeline);

         // Grab the streaming instance buffer handle once
         R_Sokol_Buffer* stream_buf = Core_R_Sokol_BufferFromHandle(_sokol_state->ui_rect_buffer);
         sg_buffer       inst_sg_buf = (sg_buffer){.id = stream_buf->sokol_buffer_handle.id};

         //- rjf: draw each batch group
         for (R_BatchGroup2DNode* group_n = rect_batch_groups->first; group_n != 0; group_n = group_n->next) {
            R_BatchList*          batches = &group_n->batches;
            R_BatchGroup2DParams* group_params = &group_n->params;

            // Nothing to draw?
            if (batches->byte_count == 0 || batches->bytes_per_inst == 0) {
               continue;
            }

            R_Sokol_Tex2D* texture = &r_sokol_tex2d_nil;
            { // Apply uniforms for batch group
               R_Handle tex_handle = group_params->tex;
               if (Core_R_HandleMatch(tex_handle, Core_R_HandleZero())) {
                  tex_handle = _sokol_state->dummy_texture;
               };
               texture = Core_R_Sokol_Tex2DFromHandle(tex_handle);

               Rng2F32          client_rect = wm_client_rect_from_window(window);
               R_Sokol_Uniforms uniforms = (R_Sokol_Uniforms){
                   .screen_resolution = {(int)(client_rect.max.x - client_rect.min.x), (int)(client_rect.max.y - client_rect.min.y)},
                   .texture_t2d_size_px = (Vec2F32){{texture->size.x, texture->size.y}}};

               sg_apply_uniforms(0, &SG_RANGE(uniforms));
            }

            { // Scissor to the group's clip, which bgz_draw's
              // clip stack sets. A zero clip means none - the whole window. An
              // empty one (clipped against something it doesn't overlap) draws
              // nothing.
               Rng2F32 clip = group_params->clip;

               if (clip.x0 == 0 && clip.y0 == 0 && clip.x1 == 0 && clip.y1 == 0) {
                  Vec2F32 window_dim = dim_2f32(wm_client_rect_from_window(window));
                  sg_apply_scissor_rectf(0, 0, window_dim.x, window_dim.y, true);
               }
               else if (clip.x0 >= clip.x1 || clip.y0 >= clip.y1) {
                  continue;
               }
               else {
                  sg_apply_scissor_rectf(clip.x0, clip.y0, clip.x1 - clip.x0, clip.y1 - clip.y0, true);
               }
            }

            // Instance count = total bytes / bytes per instance
            U64 inst_count_u64 = batches->byte_count / batches->bytes_per_inst;
            if (inst_count_u64 == 0) {
               continue;
            }
            int inst_count = (int)inst_count_u64;

            // 1) Pack batch nodes into a contiguous blob
            U64 total = batches->byte_count;
            U8* packed = push_array(scratch.arena, U8, total);
            U64 off = 0;
            for (R_BatchNode* bn = batches->first; bn != 0; bn = bn->next) {
               // skip empty nodes
               if (bn->v.byte_count == 0 || bn->v.v == 0)
                  continue;

               // avoid overflow if something is inconsistent
               Assert(off + bn->v.byte_count <= total);

               MemoryCopy(packed + off, bn->v.v, bn->v.byte_count);
               off += bn->v.byte_count;
            }
            Assert(off == total); // Should match exactly

            // 2) Upload contiguous bytes to the streaming instance buffer
            int         buffer_offset = sg_append_buffer(inst_sg_buf, &(sg_range){.ptr = packed, .size = total});
            sg_bindings bind = {
                .vertex_buffers[0] = inst_sg_buf,
                .vertex_buffer_offsets[0] = buffer_offset,
                .views[0] = texture->sokol_image_view,
                .samplers[0] = _sokol_state->linear_sampler};
            sg_apply_bindings(&bind);

            sg_draw(0, 4, inst_count);
            stats->draw_count += 1;
            stats->rect_count += inst_count_u64;
            stats->upload_bytes += total;
         }

         { // @Added(clip stack) Leave the scissor open for whatever draws next.
            Vec2F32 window_dim = dim_2f32(wm_client_rect_from_window(window));
            sg_apply_scissor_rectf(0, 0, window_dim.x, window_dim.y, true);
         }

         scratch_end(scratch);
#if 0
				sg_apply_pipeline(_sokol_state->ui_pipeline);
				R_Sokol_Tex2D* texture = Core_R_Sokol_Tex2DFromHandle(params->texture);

				//If user didn't pass texture then fallback to dummy texture
				if(texture == &r_sokol_tex2d_nil) {
					texture = Core_R_Sokol_Tex2DFromHandle(_sokol_state->dummy_texture);
				}

				R_Sokol_Buffer* ui_rect_buffer = Core_R_Sokol_BufferFromHandle(_sokol_state->ui_rect_buffer);
				sg_update_buffer((sg_buffer) { .id = ui_rect_buffer->sokol_buffer_handle.id }, &(sg_range) { params->rects.v, (U64)params->rects.byte_count });

				sg_bindings bind = {
					.vertex_buffers[0] = ui_rect_buffer->sokol_buffer_handle,
					.views[0] = texture->sokol_image_view,
					.samplers[0] = _sokol_state->linear_sampler
				};
				sg_apply_bindings(&bind);

				Rng2F32 client_rect = wm_client_rect_from_window(window);
				R_Sokol_Uniforms uniforms = (R_Sokol_Uniforms) { .screen_resolution = { (int)(client_rect.max.x - client_rect.min.x), (int)(client_rect.max.y - client_rect.min.y) } };
				sg_apply_uniforms(0, &SG_RANGE(uniforms));

				sg_draw(0, 4, params->num_rects/*instances*/);// Since indexed rendering middle param asks for number of indices used. See sokol and search 'elements' for detail on draw call
#endif
      }
      }
   }
}

R_FrameStats Core_R_LastFrameStats(void) {
   return _frame_stats_last;
}

R_MessageList Core_R_TakeMessages(Arena* arena) {
   R_MessageList result = {0};
   result.dropped_count = _messages.dropped_count;
   for (R_Message* m = _messages.first; m != 0; m = m->next) {
      R_Message* copy = push_array(arena, R_Message, 1);
      *copy           = *m;
      copy->next      = 0;
      copy->tag       = push_str8_copy(arena, m->tag);
      copy->text      = push_str8_copy(arena, m->text);
      copy->file      = push_str8_copy(arena, m->file);
      SLLQueuePush(result.first, result.last, copy);
      result.count += 1;
   }

   MemoryZeroStruct(&_messages);
   if (_message_arena != 0) {
      arena_clear(_message_arena);
   }
   return result;
}

void Core_R_Shutdown(void) {
   // sokol first: it owns the buffers, samplers, shaders and pipelines. The
   // textures it was handed (Core_R_Tex2DAlloc) are ours to delete after.
   sg_shutdown();

   for (R_Sokol_Tex2D* tex = _sokol_state->first_tex2d; tex != 0; tex = tex->all_next) {
      if (tex->gl_texture != 0) {
         glDeleteTextures(1, &tex->gl_texture);
         tex->gl_texture = 0;
      }
   }
   _sokol_state->first_pending_destroy_tex2d = 0;

   glXMakeCurrent(_gl_state->display, None, 0);
   glXDestroyContext(_gl_state->display, _gl_state->context);
   XDestroyWindow(_gl_state->display, _gl_state->init_window);
   _gl_state->context = 0;
}

// TODO: Just assert stage image is being rendered to and then display image details to user
void _SokolTraceHookCallBack_BeginPass(const sg_pass* pass, void* user_data) {
   UnusedVariable(user_data);

   { // Identify render buffer and width/height
      B32     using_attachment = (pass->attachments.colors[0].id != 0);
      String8 active_buffer = using_attachment ? str8_lit("offscreen") : str8_lit("swapchain");

      int width = 0, height = 0;
      if (using_attachment) {
         sg_view  v = pass->attachments.colors[0];
         sg_image img = sg_query_view_image(v);

         // 3) Identify which offscreen target (compare sg_image ids you own)
         for (R_Sokol_Window* r_window = _first_window; r_window != 0; r_window = r_window->next) {
            if (img.id == r_window->stage_image.id) {
               active_buffer = str8_lit("stage image");
            }
         }

         // 4) Query size (note: this is base size, not mip-adjusted)
         sg_image_desc desc = sg_query_image_desc(img);
         width = desc.width;
         height = desc.height;
      }
      else {
         width = pass->swapchain.width;
         height = pass->swapchain.height;
      }
      UnusedVariable(active_buffer);
      UnusedVariable(width);
      UnusedVariable(height);

   }
}

void _SokolTraceHookCallBack_ApplyPipeline(sg_pipeline pip, void* user_data) {
   UnusedVariable(user_data);
   sg_pipeline_desc pip_desc = sg_query_pipeline_desc(pip);
   sg_shader_desc   shader_desc = sg_query_shader_desc(pip_desc.shader);
   UnusedVariable(shader_desc);
}

void _SokolTraceHookCallBack_EndPass() {
}
