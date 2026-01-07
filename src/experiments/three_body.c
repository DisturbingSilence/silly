/*
    THREE_BODY_SIMULATION

    Arguments[name: type - default value,[min,max]]:
        radius      : U32 - 5,[0,255]
        num_steps   : U32 - 5000
        gravity     : F32 - 6.67430e-11
        time_step   : F32 - 0.001

        mass_a      : F32 - 2e10
        mass_b      : F32 - 2e10
        mass_c      : F32 - 2e10

        pos_a_x     : F32 - -1.0
        pos_a_y     : F32 -  0.0
        pos_b_x     : F32 -  0.0
        pos_b_y     : F32 -  0.0
        pos_c_x     : F32 -  1.0
        pos_c_y     : F32 -  0.0

        vel_a_x     : F32 -  0.0
        vel_a_y     : F32 -  0.5
        vel_b_x     : F32 -  0.0
        vel_b_y     : F32 -  0.0
        vel_c_x     : F32 -  0.0
        vel_c_y     : F32 - -0.5

        color_a_r   : U32 - 0,[0,255]
        color_a_g   : U32 - 0,[0,255]
        color_a_b   : U32 - 255,[0,255]
        color_b_r   : U32 - 0,[0,255]
        color_b_g   : U32 - 255,[0,255]
        color_b_b   : U32 - 0,[0,255]
        color_c_r   : U32 - 255,[0,255]
        color_c_g   : U32 - 0,[0,255]
        color_c_b   : U32 - 0,[0,255]
*/
#include <math.h>
#include <string.h>

#include <silly/sim.h>
#include <silly/common.h>
#include <silly/renderer.h>

typedef struct
{
	double x,y;
} vec_t;

static double length(vec_t v)
{
    return sqrt(v.x * v.x + v.y * v.y);
}

static vec_t vec_sub(vec_t a,vec_t b)
{
    vec_t res = {
        .x = a.x - b.x,
        .y = a.y - b.y
    };
    return res;
}

static vec_t vec_add(vec_t a,vec_t b)
{
    vec_t res = {
        .x = a.x + b.x,
        .y = a.y + b.y
    };
    return res;
}

static vec_t vec_muls(vec_t a,double scalar)
{
    vec_t res = {
        .x = a.x * scalar,
        .y = a.y * scalar
    };
    return res;
}
typedef struct
{
    u32 width;
    u32 height;
    u8 radius;

    vec_t* positions;
    vec_t* velocities;
    u8* trails;

    double G;
    double masses[3];
    u8 colors[3][3];
    u32 num_steps;
    double time_step;
    double max_sim_val;
    u32 current_step;
    u8 is_calculated;
} three_body_cfg_t;

EXPOSED_FUNC void three_body_free(void* config)
{
    if(!config) return;
    three_body_cfg_t* cfg = (three_body_cfg_t*)config;
    kfree(cfg->positions);
    kfree(cfg);
}
static vec_t body_func(vec_t r1,vec_t r2,vec_t r3,double mass2,double mass3,double G)
{
    vec_t dr_dt;
    vec_t r1_r3 = vec_sub(r1, r3);
    vec_t r1_r2 = vec_sub(r1, r2);

    double epsilon = 1e-5;
    double mag_r1_r2 = length(r1_r2) + epsilon;
    double mag_r1_r3 = length(r1_r3) + epsilon;

    dr_dt = vec_muls(r1_r2, -G * mass2 / pow(mag_r1_r2, 3));
    return vec_add(dr_dt, vec_muls(r1_r3,-G * mass3 / pow(mag_r1_r3, 3)));
}
static void get_accelerations(vec_t* pos,vec_t* acc,double* masses,double G)
{
    acc[0] = body_func(pos[0], pos[1], pos[2], masses[1], masses[2],G);
    acc[1] = body_func(pos[1], pos[2], pos[0], masses[2], masses[0],G);
    acc[2] = body_func(pos[2], pos[0], pos[1], masses[0], masses[1],G);
}
EXPOSED_FUNC void three_body_update([[maybe_unused]]void* config)
{
    three_body_cfg_t* cfg = (three_body_cfg_t*)config;
    if(cfg->is_calculated) return;
    cfg->max_sim_val = -20;
    double half_ts = cfg->time_step / 2.0;
    for (u32 i = 1; i < cfg->num_steps; ++i)
	{
        vec_t* prev_pos = &cfg->positions[(i - 1) * 3];
        vec_t* prev_vel = &cfg->velocities[(i - 1) * 3];
        vec_t kx[4][3], kv[4][3];
        vec_t temp_pos[3],temp_vel[3];

        memcpy(kx[0],prev_vel,sizeof(vec_t) * 3);
        get_accelerations(prev_pos, kv[0],cfg->masses,cfg->G);

        for(int b = 0;b < 3;b++)
        {
            temp_pos[b] = vec_add(prev_pos[b],vec_muls(kx[0][b],half_ts));
            temp_vel[b] = vec_add(prev_vel[b],vec_muls(kv[0][b],half_ts));
            kx[1][b] = temp_vel[b];
        }
        get_accelerations(temp_pos, kv[1],cfg->masses,cfg->G);

        for(int b = 0; b < 3;b++)
        {
            temp_pos[b] = vec_add(prev_pos[b],vec_muls(kx[1][b],half_ts));
            temp_vel[b] = vec_add(prev_vel[b],vec_muls(kv[1][b],half_ts));
            kx[2][b] = temp_vel[b];
        }
        get_accelerations(temp_pos, kv[2],cfg->masses,cfg->G);

        for(int b = 0;b < 3;b++)
        {
            temp_pos[b] = vec_add(prev_pos[b],vec_muls(kx[2][b],cfg->time_step));
            temp_vel[b] = vec_add(prev_vel[b],vec_muls(kv[2][b],cfg->time_step));
            kx[3][b] = temp_vel[b];
        }
        get_accelerations(temp_pos, kv[3],cfg->masses,cfg->G);

        prev_pos += 3;
        prev_vel += 3;
        for (int b = 0; b < 3; b++)
        {
            vec_t dr = vec_muls(vec_add(vec_add(kx[0][b], vec_muls(vec_add(kx[1][b], kx[2][b]), 2.0)), kx[3][b]), cfg->time_step / 6.0);
            vec_t dv = vec_muls(vec_add(vec_add(kv[0][b], vec_muls(vec_add(kv[1][b], kv[2][b]), 2.0)), kv[3][b]), cfg->time_step / 6.0);

            prev_pos[b] = vec_add(prev_pos[b - 3], dr);
            prev_vel[b] = vec_add(prev_vel[b - 3], dv);
            cfg->max_sim_val = MAX(cfg->max_sim_val,length(prev_pos[b]));
        }
    }
    cfg->max_sim_val += 0.5;
    cfg->is_calculated = 1;
}
static i32 to_ndc(double v, double max_val,i32 dim)
{
    dim /= 2;
    return ((v / max_val) * dim) + dim;
}

EXPOSED_FUNC void three_body_render(void* config, rendering_context_t* ctx)
{
    three_body_cfg_t* cfg = (three_body_cfg_t*)config;

    for (u32 idx = 0;idx < ctx->total_image_size;idx++)
    {
        cfg->trails[idx] = (u8)(cfg->trails[idx] * 0.999);
    }
    clear_color(ctx,0);
    if(cfg->current_step > cfg->num_steps) cfg->current_step  = 0;
    i32 i = cfg->current_step;
    i32 vidx = i * 3;
    i32 positions[] =
    {
        to_ndc(cfg->positions[vidx + 0].x, cfg->max_sim_val, cfg->width),
        to_ndc(-cfg->positions[vidx + 0].y, cfg->max_sim_val, cfg->height),

        to_ndc(cfg->positions[vidx + 1].x, cfg->max_sim_val, cfg->width),
        to_ndc(-cfg->positions[vidx + 1].y, cfg->max_sim_val, cfg->height),

        to_ndc(cfg->positions[vidx + 2].x, cfg->max_sim_val, cfg->width),
        to_ndc(-cfg->positions[vidx + 2].y, cfg->max_sim_val, cfg->height)
    };

    memcpy(ctx->back_buffer,cfg->trails,ctx->total_image_size);
    for (int b = 0; b < 3; b++)
    {
        set_pen_color(ctx,cfg->colors[b][0],cfg->colors[b][1],cfg->colors[b][2],255);
        draw_circle_filled(ctx,positions[b * 2 + 0],positions[b * 2 + 1],cfg->radius);
        for (int dy = -2; dy <= 2; dy++)
        {
            for (int dx = -2; dx <= 2; dx++)
            {
                int nx = positions[b * 2 + 0] + dx;
                int ny = positions[b * 2 + 1] + dy;
                if (nx >= 0 && nx < (int)cfg->width && ny >= 0 && ny < (int)cfg->height)
                {
                    int idx = (ny * cfg->width + nx) * 4;
                    cfg->trails[idx + 0] = cfg->colors[b][0];
                    cfg->trails[idx + 1] = cfg->colors[b][1];
                    cfg->trails[idx + 2] = cfg->colors[b][2];
                    cfg->trails[idx + 3] = 255;
                }
            }
        }
    }
    cfg->current_step++;
}

EXPOSED_FUNC i32 three_body_init(node_t* args,simulation_t* sim)
{
    if(!sim) return -1;

    three_body_cfg_t* cfg = kmalloc(sizeof(three_body_cfg_t));
    memset(cfg,0,sizeof(three_body_cfg_t));
    u32 temp_u32,err;
    float temp_float;
    get_arg(args,"res_width",&temp_u32);
    cfg->width  = temp_u32;
    get_arg(args,"res_height",&temp_u32);
    cfg->height = temp_u32;
    err = get_arg(args,"mass_a",&temp_float);
    cfg->masses[0] = err == REAL32_TYPE ? temp_float : 2e10;
    err = get_arg(args,"mass_b",&temp_float);
    cfg->masses[1] = err == REAL32_TYPE ? temp_float : 2e10;
    err = get_arg(args,"mass_c",&temp_float);
    cfg->masses[2] = err == REAL32_TYPE ? temp_float : 2e10;
    err = get_arg(args,"radius",&temp_u32);
    cfg->radius = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 5;
    err = get_arg(args,"num_steps",&temp_u32);
    cfg->num_steps= err == UINT32_TYPE ? temp_u32 : 5000;
    err = get_arg(args,"gravity",&temp_float);
    cfg->G = err == REAL32_TYPE ? temp_float : 6.67430e-11;
    err = get_arg(args,"time_step",&temp_float);
    cfg->time_step = err == REAL32_TYPE ? temp_float : 0.001;

    cfg->positions = kmalloc(cfg->num_steps * sizeof(vec_t) * 3 * 2 + cfg->width * cfg->height * 4);
    cfg->velocities = cfg->positions + cfg->num_steps * 3;
    cfg->trails = (u8*)(cfg->velocities + cfg->num_steps * 3);
    memset(cfg->trails,0,cfg->width * cfg->height * 4);

    err = get_arg(args,"pos_a_x",&temp_float);
    cfg->positions[0].x = err == REAL32_TYPE ? temp_float : -1.0;
    err = get_arg(args,"pos_a_y",&temp_float);
    cfg->positions[0].y = err == REAL32_TYPE ? temp_float : 0.0;
    err = get_arg(args,"pos_b_x",&temp_float);
    cfg->positions[1].x = err == REAL32_TYPE ? temp_float : 0.0;
    err = get_arg(args,"pos_b_y",&temp_float);
    cfg->positions[1].y = err == REAL32_TYPE ? temp_float : 0.0;
    err = get_arg(args,"pos_c_x",&temp_float);
    cfg->positions[2].x = err == REAL32_TYPE ? temp_float : 1.0;
    err = get_arg(args,"pos_c_y",&temp_float);
    cfg->positions[2].y = err == REAL32_TYPE ? temp_float : 0.0;

    err = get_arg(args,"vel_a_x",&temp_float);
    cfg->velocities[0].x = err == REAL32_TYPE ? temp_float : 0.0;
    err = get_arg(args,"vel_a_y",&temp_float);
    cfg->velocities[0].y = err == REAL32_TYPE ? temp_float : 0.5;
    err = get_arg(args,"vel_b_x",&temp_float);
    cfg->velocities[1].x = err == REAL32_TYPE ? temp_float : 0.0;
    err = get_arg(args,"vel_b_y",&temp_float);
    cfg->velocities[1].y = err == REAL32_TYPE ? temp_float : 0.0;
    err = get_arg(args,"vel_c_x",&temp_float);
    cfg->velocities[2].x = err == REAL32_TYPE ? temp_float : 0.0;
    err = get_arg(args,"vel_c_y",&temp_float);
    cfg->velocities[2].y = err == REAL32_TYPE ? temp_float : -0.5;

    err = get_arg(args,"color_a_r",&temp_u32);
    cfg->colors[0][0] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;
    err = get_arg(args,"color_a_g",&temp_u32);
    cfg->colors[0][1] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;
    err = get_arg(args,"color_a_b",&temp_u32);
    cfg->colors[0][2] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;

    err = get_arg(args,"color_b_r",&temp_u32);
    cfg->colors[1][0] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;
    err = get_arg(args,"color_b_g",&temp_u32);
    cfg->colors[1][1] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;
    err = get_arg(args,"color_b_b",&temp_u32);
    cfg->colors[1][2] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;

    err = get_arg(args,"color_c_r",&temp_u32);
    cfg->colors[2][0] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;
    err = get_arg(args,"color_c_g",&temp_u32);
    cfg->colors[2][1] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;
    err = get_arg(args,"color_c_b",&temp_u32);
    cfg->colors[2][2] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;

    cfg->current_step  = 0;
    cfg->is_calculated = 0;
    sim->config = cfg;
    return 0;
}
