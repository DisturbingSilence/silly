/*
    MANDELBROT ANIMATION

    Arguments[name: type - default value,[min,max]]:
        step_size       : F32 - 1.0
        turn_angle      : F32 - 0.25
        num_agents      : U32 - 0.9% of image area
        sensor_dist     : F32 - 13.0
        deposit_amount  : F32 - 100
        decay_factor    : F32 - 0.1
        sensor_angle    : F32 - 45
        color_a         : U32 - 255,[0,255]
        color_g         : U32 - 255,[0,255]
        color_b         : U32 - 255,[0,255]

        color_scheme    : U32 - 0,[0,2]
        max_iterations  : U32 - 64
        progress_speed  : F32 - 0.001
        zoom            : F32 - 1
        zoom_mult       : F32 - 1
        target_x        : F32 - -0.743643887
        target_y        : F32 - 0.131825904
*/
#include <math.h>

#include <silly/sim.h>
#include <silly/common.h>
#include <silly/renderer.h>

typedef struct
{
    u16         width;
    u16         height;
    double      progress;

    // CONFIG
    u32 color_scheme;
    i32 max_iterations;
    double progress_speed;
    double zoom;
    double zoom_mult;
    double target_x;
    double target_y;
} mbrot_cfg_t;

EXPOSED_FUNC void mandelbrot_free(void* config)
{
    if(!config) return;
    kfree(config);
}
EXPOSED_FUNC void mandelbrot_update([[maybe_unused]]void* config)
{
    return;
}
static double hue_to_rgb(double p, double q, double t)
{
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0/6.0) return p + (q - p) * 6.0 * t;
    if (t < 1.0/2.0) return q;
    if (t < 2.0/3.0) return p + (q - p) * (2.0/3.0 - t) * 6.0;
    return p;
}
static void hsl_to_rgb(double h, double s, double l, u8 *r, u8 *g, u8 *b)
{
    if (s == 0)
    {
        *r = *g = *b = (u8)(l * 255);
    }
    else
    {
        double q = l < 0.5 ? l * (1.0 + s) : l + s - l * s;
        double p = 2.0 * l - q;
        *r = (u8)(hue_to_rgb(p, q, h + 1.0/3.0) * 255);
        *g = (u8)(hue_to_rgb(p, q, h) * 255);
        *b = (u8)(hue_to_rgb(p, q, h - 1.0/3.0) * 255);
    }
}
EXPOSED_FUNC void mandelbrot_render(void* config,rendering_context_t* ctx) {
    mbrot_cfg_t* cfg = config;

    cfg->zoom *= cfg->zoom_mult;
    cfg->progress += cfg->progress_speed;
    if(cfg->progress > 1 || cfg->progress < 0) cfg->progress_speed *= -1;

    double aspect_ratio = (double)cfg->width / cfg->height;
    for (i32 x = 0; x < cfg->width; ++x)
    {
        for (i32 y = 0; y < cfg->height; ++y)
        {
            double ca = (x - cfg->width / 2.0) / (0.5 * cfg->zoom * cfg->width) * aspect_ratio + cfg->target_x;
            double cb = (y - cfg->height / 2.0) / (0.5 * cfg->zoom * cfg->height) + cfg->target_y;
            double za = 0, zb = 0,sum;
            i32 iter = 0;

            while (iter < cfg->max_iterations)
            {
                double za2 = za * za;
                double zb2 = zb * zb;
                sum = za2 + zb2;

                if (sum > 16.0) break;

                zb = 2.0 * za * zb + cb;
                za = za2 - zb2 + ca;
                iter++;
            }

            u8 r = 0, g = 0, b = 0;

            if (cfg->color_scheme == 0)
            {
                u8 lum = MAP(iter,0.0,cfg->max_iterations,0,255);
                r = g = b = lum;
            }
            else if(cfg->color_scheme >=1)
            {
                if(iter < cfg->max_iterations)
                {
                    double nu = iter + 1 - log(log(sqrt(sum)))/log(2.0);
                    double hue = nu / cfg->max_iterations;
                    hue = fmod(hue * 5.0 + cfg->progress, 1.0);
                    if (cfg->color_scheme == 2)
                    {
                        hsl_to_rgb(cfg->progress + hue, 0.8, 0.5, &r, &g, &b);
                    }
                    else
                    {
                        hsl_to_rgb(hue,0.8,0.5,&r,&g,&b);
                    }
                }
                else
                {
                    r = g = b = 0;
                }
            }
            PUT_PIXEL_RGB(ctx, x, y, r, g, b);
        }
    }
}
EXPOSED_FUNC i32 mandelbrot_init(node_t* args,simulation_t* sim)
{
    if(!sim) return -1;

    mbrot_cfg_t* cfg = kmalloc(sizeof(mbrot_cfg_t));
    memset(cfg,0,sizeof(mbrot_cfg_t));
    u32 temp_u32;
    get_arg(args,"res_width",&temp_u32);
    cfg->width  = temp_u32;
    get_arg(args,"res_height",&temp_u32);
    cfg->height = temp_u32;

    u32 err;
    float temp_float;
    err = get_arg(args,"color_scheme",&temp_u32);
    cfg->color_scheme         = err == UINT32_TYPE ? CLAMP(temp_u32,0,2) : 0;
    err = get_arg(args,"max_iterations",&temp_u32);
    cfg->max_iterations       = err == UINT32_TYPE ? temp_u32 : 64;
    err = get_arg(args,"progress_speed",&temp_float);
    cfg->progress_speed       = err == REAL32_TYPE ? CLAMP(temp_float,0.0,1.0) : 0.001;
    err = get_arg(args,"zoom",&temp_float);
    cfg->zoom                 = err == REAL32_TYPE ? temp_float : 1;
    err = get_arg(args,"zoom_mult",&temp_float);
    cfg->zoom_mult            = err == REAL32_TYPE ? temp_float : 1;
    err = get_arg(args,"target_x",&temp_float);
    cfg->target_x            = err == REAL32_TYPE ? temp_float : -0.743643887;
    err = get_arg(args,"target_y",&temp_float);
    cfg->target_y            = err == REAL32_TYPE ? temp_float : 0.131825904;

    cfg->progress = 0.0;
    sim->config = cfg;
    return 0;
}
