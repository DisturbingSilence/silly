#include <silly/renderer.h>
#include <silly/common.h>
#include <stdio.h>
#include <stdlib.h>

#include <SDL3/SDL.h>

rendering_context_t* create_renderer(u16 width,u16 height,u16 resolution_x,u16 resolution_y)
{

    if (!SDL_SetAppMetadata(WINDOW_NAME, "1.0", "com.disturbing_silence.silly"))
    {
        LOG_WARNING("Failed to set some app metadata");
    }
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        LOG_CRITICAL("Failed to initialize SDL. Reason:\n");
        LOG_CRITICAL(SDL_GetError());
        return NULL;
    }
    rendering_context_t* ctx = kmalloc(sizeof(rendering_context_t));
    memset(ctx,0,sizeof(rendering_context_t));
    ctx->window = SDL_CreateWindow(WINDOW_NAME,width,height,0);
    if(!ctx->window)
    {
        LOG_CRITICAL("Failed to create window. Reason:");
        LOG_CRITICAL(SDL_GetError());
        SDL_Quit();
        return NULL;
    }
    ctx->renderer = SDL_CreateRenderer(ctx->window,NULL);
    if(!ctx->renderer)
    {
        LOG_CRITICAL("Failed to create renderer. Reason:");
        LOG_CRITICAL(SDL_GetError());
        SDL_DestroyWindow(ctx->window);
        kfree(ctx);
        SDL_Quit();
        return NULL;
    }
    ctx->width = width;
    ctx->height = height;
    ctx->res_width = resolution_x;
    ctx->res_height = resolution_y;
    ctx->total_image_size = resolution_x * resolution_y * sizeof(u32);
    // if format is changed here - clear_color() will stop working(alpha issues)
    ctx->framebuffer = SDL_CreateTexture(ctx->renderer,SDL_PIXELFORMAT_XRGB8888,SDL_TEXTUREACCESS_STREAMING,resolution_x,resolution_y);


    if (!ctx->framebuffer)
    {
        LOG_CRITICAL("Failed to create SDL Texture. Reason:");
        LOG_CRITICAL(SDL_GetError());
        SDL_DestroyRenderer(ctx->renderer);
        SDL_DestroyWindow(ctx->window);
        kfree(ctx);
        SDL_Quit();
        return NULL;
    }
    ctx->back_buffer = kmalloc(ctx->total_image_size);
    ctx->front_buffer = kmalloc(ctx->total_image_size);
    SDL_SetRenderVSync(ctx->renderer,1);
    //SDL_SetRenderLogicalPresentation(ctx->renderer, 400,400, SDL_LOGICAL_PRESENTATION_STRETCH);

    ctx->state_flags = STATE_FLAG_RUNNING;

    return ctx;
}
void clear_color(rendering_context_t* ctx,u8 grayscale)
{
    memset(ctx->back_buffer,grayscale,ctx->total_image_size);
}

void swap_buffers(rendering_context_t* ctx)
{
    memcpy(ctx->front_buffer,ctx->back_buffer,ctx->total_image_size);
    SDL_UpdateTexture(ctx->framebuffer,NULL,ctx->back_buffer,ctx->res_width * sizeof(u32));
    SDL_FRect dst = {0, 0, ctx->width, ctx->height};
    SDL_RenderTexture(ctx->renderer, ctx->framebuffer, NULL, &dst);
    SDL_RenderPresent(ctx->renderer);
}
void destroy_renderer(rendering_context_t* ctx)
{
    if(!ctx) return;

    SDL_DestroyTexture(ctx->framebuffer);
    SDL_DestroyRenderer(ctx->renderer);
    SDL_DestroyWindow(ctx->window);
    kfree(ctx->back_buffer);
    kfree(ctx->front_buffer);
    kfree(ctx);
#ifdef SILLY_DEBUG
    u64 num_alloc_bytes = get_num_allocated_bytes();
    if(num_alloc_bytes != 0)
    {
        printf("Memory leak detected.%ld bytes lost.\n",num_alloc_bytes);
    }
    else
    {
        LOG_INFO("Successfull app termination.\n");
    }
#endif
    SDL_Quit();
}
void set_pen_color(rendering_context_t* ctx,u8 r,u8 g,u8 b,u8 a)
{
    ctx->pen_r = r;
    ctx->pen_g = g;
    ctx->pen_b = b;
    ctx->pen_a = a;
}
i32 is_point_in_bounds(rendering_context_t* ctx,i32 x,i32 y)
{
    return 0 <= x && x < ctx->res_width && 0 <= y && y < ctx->res_height;
}
void draw_line(rendering_context_t* ctx,i32 x0,i32 y0,i32 x1,i32 y1)
{
    i32 dx =  abs(x1-x0), sx = x0<x1 ? 1 : -1;
    i32 dy = -abs(y1-y0), sy = y0<y1 ? 1 : -1;
    i32 err = dx + dy, e2;

    for(;;)
    {
        PUT_PIXEL(ctx,x0,y0);
        //PUT_PIXEL_RGB(ctx,x0,y0,255,255,255);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}
void draw_circle_filled(rendering_context_t* ctx,int cx, int cy,int radius)
{
    i32 r2 = radius * radius;

    for (i32 y = cy - radius; y <= cy + radius; y++)
    {
        if (y < 0 || y >= ctx->res_height) continue;

        for (i32 x = cx - radius; x <= cx + radius; x++)
        {
            if (x < 0 || x >= ctx->res_width) continue;
            i32 dx = x - cx;
            i32 dy = y - cy;

            if (dx * dx + dy * dy <= r2) PUT_PIXEL(ctx,x,y);
        }
    }
}
void draw_circle_hollow(rendering_context_t* ctx,i32 cx,i32 cy,i32 r,i32 thickness)
{
    int outer2 = r * r;
    int inner = r - thickness;
    if (inner < 0) inner = 0;
    int inner2 = inner * inner;

    for (int y = cy - r; y <= cy + r; y++) {
        if (y < 0 || y >= ctx->res_height) continue;

        for (int x = cx - r; x <= cx + r; x++) {
            if (x < 0 || x >= ctx->res_width) continue;

            int dx = x - cx;
            int dy = y - cy;
            int d2 = dx * dx + dy * dy;

            if (d2 <= outer2 && d2 >= inner2) PUT_PIXEL(ctx,x,y);
        }
    }
}
