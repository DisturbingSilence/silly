#pragma once
#include <silly/common.h>
#include <stdatomic.h>

struct SDL_Window;
struct SDL_Texture;
struct SDL_Renderer;

#define COLOR_RGBA(r,g,b,a) (a << 24 | r << 16 | g << 8 | b)
#define COLOR_RGB(r,g,b) (COLOR_RGBA(r,g,b,255))

#define PUT_PIXEL_RGBA_I(ctx,idx,r,g,b,a) (*(u32*)&ctx->back_buffer[idx] = COLOR_RGBA(r,g,b,a))
#define PUT_PIXEL_RGB_I(ctx,idx,r,g,b) PUT_PIXEL_RGBA_I(ctx,idx,r,g,b,255)

#define PUT_PIXEL_RGBA(ctx,x,y,r,g,b,a) PUT_PIXEL_RGBA_I(ctx,(x + y * ctx->res_width) * 4,r,g,b,a)
#define PUT_PIXEL_RGB(ctx,x,y,r,g,b) PUT_PIXEL_RGBA(ctx,x,y,r,g,b,255)

#define PUT_PIXEL(ctx,x,y) PUT_PIXEL_RGBA(ctx,x,y,ctx->pen_r,ctx->pen_g,ctx->pen_b,ctx->pen_a)
#define PUT_PIXEL_I(ctx,i) PUT_PIXEL_RGBA_I(ctx,i,ctx->pen_r,ctx->pen_g,ctx->pen_b,ctx->pen_a)

#define STATE_FLAG_PAUSED       (1u << 0)
#define STATE_FLAG_RUNNING      (1u << 1)
#define STATE_FLAG_SIM_READY    (1u << 2)
struct rendering_context_t
{
    struct SDL_Window*      window;
    struct SDL_Texture*     framebuffer;
    struct SDL_Renderer*    renderer;

    double frame_time;

    u16 width;
    u16 height;
    // size of internal texture that affects simulation resolution
    u16 res_width;
    u16 res_height;
    u32 total_image_size;

    u8* front_buffer;
    // modified by sim thread and copied into front buffer on every swap_buffers() call
    u8* back_buffer;

    u8 state_flags;

    u32 pen_r : 8;
    u32 pen_g : 8;
    u32 pen_b : 8;
    u32 pen_a : 8;
    /*u8 is_paused  : 1;
    u8 is_running : 1;
    u8 is_sim_ready : 1;
    u8            : 5;
    */

};
rendering_context_t* create_renderer(u16 width,u16 height,u16 resolution_x,u16 resolution_y);
void destroy_renderer(rendering_context_t* ctx);
void swap_buffers(rendering_context_t* ctx);
void clear_color(rendering_context_t* ctx,u8 grayscale);

void set_pen_color(rendering_context_t* ctx,u8 r,u8 g,u8 b,u8 a);
void draw_line(rendering_context_t* ctx,i32 x1,i32 y1,i32 x2,i32 y2);
void draw_circle_filled(rendering_context_t* ctx,i32 cx,i32 cy,i32 r);
void draw_circle_hollow(rendering_context_t* ctx,i32 cx,i32 cy,i32 r,i32 thickness);
