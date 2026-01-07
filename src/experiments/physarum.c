/*
    PHYSARUM POLYCEPHALUM SIMULATION

    Based on:
        Characteristics of Pattern
        Formation and Evolution in
        Approximations of Physarum
        Transport Networks by Jeff Jones(2010)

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
*/
#include <math.h>
#include <string.h>
#include <stdio.h>

#include <silly/sim.h>
#include <silly/common.h>
#include <silly/renderer.h>

typedef struct
{
    i16         width;
    i16         height;
    u32         map_size;

    // all of these come from the same allocation
    // just point to different offsets of it
    // only `trail_map` should be freed
    float*      trail_map;
    float*      diffuse_map;
    // 4 pointers below construct all agents
    float*      x_pos;
    float*      y_pos;
    float*      x_dir;
    float*      y_dir;

    // CONFIG
    u32         num_agents;
    float       sensor_dist;
    float       sensor_angle;
    float       turn_angle;
    float       step_size;
    float       deposit_amount;
    float       decay_factor;
    u8 color_a;
    u8 color_g;
    u8 color_b;

} physarum_cfg_t;

static i32 get_index(physarum_cfg_t* cfg,i32 x,i32 y)
{
    x = x % cfg->width; if (x < 0) x += cfg->width;
    y = y % cfg->height; if (y < 0) y += cfg->height;
    return y * cfg->width + x;
}
static float sense_pheromone(physarum_cfg_t* cfg,float px, float py)
{
    i32 ix = (i32)round(px);
    i32 iy = (i32)round(py);
    return cfg->trail_map[get_index(cfg,ix, iy)];
}
static void update_agents_scalar(physarum_cfg_t* cfg)
{
    const float sensor_angle_cos = cos(cfg->sensor_angle);
    const float sensor_angle_sin = sin(cfg->sensor_angle);

    const float turn_cos = cos(cfg->turn_angle);
    const float turn_sin = sin(cfg->turn_angle);

    float x,y,x_dir,y_dir;
    for (u32 i = 0; i < cfg->num_agents; i++)
    {
        x = cfg->x_pos[i];
        y = cfg->y_pos[i];
        x_dir = cfg->x_dir[i];
        y_dir = cfg->y_dir[i];

        float forward_sample_x = x + x_dir * cfg->sensor_dist;
        float forward_sample_y = y + y_dir * cfg->sensor_dist;

        float left_sample_x = x + (x_dir * sensor_angle_cos + y_dir * sensor_angle_sin) * cfg->sensor_dist;
        float left_sample_y = y + (y_dir * sensor_angle_cos - x_dir * sensor_angle_sin) * cfg->sensor_dist;

        float right_sample_x = x + (x_dir * sensor_angle_cos - y_dir * sensor_angle_sin) * cfg->sensor_dist;
        float right_sample_y = y + (y_dir * sensor_angle_cos + x_dir * sensor_angle_sin) * cfg->sensor_dist;

        float left_sample    = sense_pheromone(cfg,left_sample_x,    left_sample_y);
        float right_sample   = sense_pheromone(cfg,right_sample_x,   right_sample_y);
        float forward_sample = sense_pheromone(cfg,forward_sample_x, forward_sample_y);

        if (forward_sample > left_sample && forward_sample > right_sample)
        {
            // just keep going forward
        }
        else if (left_sample > right_sample)
        {
            cfg->x_dir[i] = x_dir * turn_cos + y_dir * turn_sin;
            cfg->y_dir[i] = y_dir * turn_cos - x_dir * turn_sin;
        }
        else if (right_sample > left_sample)
        {
            cfg->x_dir[i] = x_dir * turn_cos - y_dir * turn_sin;
            cfg->y_dir[i] = y_dir * turn_cos + x_dir * turn_sin;
        }
        else
        {
            if(rand_float(0,1) < 0.5)
            {
                cfg->x_dir[i] = x_dir * turn_cos + y_dir * turn_sin;
                cfg->y_dir[i] = y_dir * turn_cos - x_dir * turn_sin;
            }
            else
            {
                cfg->x_dir[i] = x_dir * turn_cos - y_dir * turn_sin;
                cfg->y_dir[i] = y_dir * turn_cos + x_dir * turn_sin;
            }
        }
        cfg->x_pos[i] = fmod(cfg->x_pos[i] + cfg->x_dir[i] * cfg->step_size,cfg->width);
        cfg->y_pos[i] = fmod(cfg->y_pos[i] + cfg->y_dir[i] * cfg->step_size,cfg->height);

        i32 deposit_idx = get_index(cfg,(i32)cfg->x_pos[i], (i32)cfg->y_pos[i]);

        cfg->trail_map[deposit_idx] += cfg->deposit_amount;
        cfg->trail_map[deposit_idx] = CLAMP(cfg->trail_map[deposit_idx],0,1000);
    }
}
static void update_pheromones_scalar(physarum_cfg_t* cfg)
{
    for (i32 y = 0; y < cfg->height; y++)
    {
        for (i32 x = 0; x < cfg->width; x++)
        {
            i32 idx = get_index(cfg,x, y);
            float sum = 0.0f;
            for (i32 dy = -1; dy <= 1; dy++)
            {
                for (i32 dx = -1; dx <= 1; dx++)
                {
                    sum += cfg->trail_map[get_index(cfg,x + dx, y + dy)];
                }
            }
            float diffused = sum / 9.0f;
            cfg->diffuse_map[idx] = diffused * cfg->decay_factor;
        }
    }
    float *temp = cfg->trail_map;
    cfg->trail_map = cfg->diffuse_map;
    cfg->diffuse_map = temp;
}
/*
void physarum_update_avx(void* config)
{
    update_agents_avx(config);
    update_pheromones_scalar(config);
}*/
void physarum_update_scalar(void* config)
{
    update_agents_scalar(config);
    update_pheromones_scalar(config);
}
static update_sim_pfn_t resolve_physarum_update()
{
    __builtin_cpu_init();
    /*if (__builtin_cpu_supports ("avx"))
    {
        printf("RUNNING AVX");
        return physarum_update_scalar;
    }*/
    return physarum_update_scalar;
}

static inline void physarum_update_impl(void* config) __attribute__((ifunc("resolve_physarum_update")));
EXPOSED_FUNC void physarum_update(void* config)
{
    physarum_update_impl(config);
}

EXPOSED_FUNC void physarum_free(void* config)
{
    if(!config) return;
    physarum_cfg_t* cfg = config;
    // due to swaps in update_pheromones()
    kfree(cfg->trail_map < cfg->diffuse_map ? cfg->trail_map : cfg->diffuse_map);
    kfree(cfg);
}
EXPOSED_FUNC void physarum_render(void* config,rendering_context_t* ctx)
{
    physarum_cfg_t* cfg = config;
    float concentration;
    for (u32 i = 0; i < cfg->map_size; i++)
    {
        concentration = cfg->trail_map[i] / 1000.f;
        PUT_PIXEL_RGB_I(ctx,i * 4,
            (u8)(concentration * cfg->color_a),
            (u8)(concentration * cfg->color_g),
            (u8)(concentration * cfg->color_b));
    }
}
EXPOSED_FUNC i32 physarum_init(node_t* args,simulation_t* sim)
{
    if(!sim) return -1;

    physarum_cfg_t* cfg = kmalloc(sizeof(physarum_cfg_t));
    memset(cfg,0,sizeof(physarum_cfg_t));
    u32 temp_u32,err;
    float temp_float;

    get_arg(args,"res_width",&temp_u32);
    cfg->width  = temp_u32;
    get_arg(args,"res_height",&temp_u32);
    cfg->height = temp_u32;

    cfg->map_size   = cfg->width * cfg->height;

    err = get_arg(args,"num_agents",&temp_u32);
    cfg->num_agents         = err == UINT32_TYPE ? temp_u32 : (cfg->map_size * 0.9);
    err = get_arg(args,"sensor_dist",&temp_float);
    cfg->sensor_dist        = err == REAL32_TYPE ? temp_float : 9;
    err = get_arg(args,"turn_angle",&temp_float);
    cfg->turn_angle         = err == REAL32_TYPE ? temp_float : 45;
    err = get_arg(args,"step_size",&temp_float);
    cfg->step_size         = err == REAL32_TYPE ? temp_float : 1.0;
    err = get_arg(args,"deposit_amount",&temp_float);
    cfg->deposit_amount     = err == REAL32_TYPE ? temp_float : 50;
    err = get_arg(args,"decay_factor",&temp_float);
    cfg->decay_factor       = err == REAL32_TYPE ? temp_float : 0.1;
    err = get_arg(args,"sensor_angle",&temp_float);
    cfg->sensor_angle       = err == REAL32_TYPE ? temp_float : 45;


    err = get_arg(args,"color_a",&temp_u32);
    cfg->color_a       = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;
    err = get_arg(args,"color_g",&temp_u32);
    cfg->color_g       = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;
    err = get_arg(args,"color_b",&temp_u32);
    cfg->color_b       = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;

    // ONLY FOR AVX2!!!
    //cfg->num_agents = ROUND_UP_TO_NEAREST(cfg->num_agents,8);

    u64 agents_size = cfg->num_agents * 4 * sizeof(float);
    u64 map_byte_size = cfg->map_size * sizeof(float);

    cfg->trail_map = kmalloc(agents_size + map_byte_size * 2);
    cfg->diffuse_map = cfg->trail_map + cfg->map_size;
    cfg->x_pos = cfg->diffuse_map + cfg->map_size;
    cfg->y_pos = cfg->x_pos + cfg->num_agents;
    cfg->x_dir = cfg->y_pos + cfg->num_agents;
    cfg->y_dir = cfg->x_dir + cfg->num_agents;

    memset(cfg->trail_map,0,agents_size + map_byte_size * 2);

    for (u32 i = 0; i < cfg->num_agents; i++)
    {
        cfg->x_pos[i] = rand_float(0,1) * cfg->width;
        cfg->y_pos[i] = rand_float(0,1) * cfg->height;
        cfg->x_dir[i] = rand_float(0,1) * cfg->height;
        cfg->y_dir[i] = rand_float(0,1) * cfg->height;
        float length = sqrt(cfg->x_dir[i] * cfg->x_dir[i] + cfg->y_dir[i] * cfg->y_dir[i]);
        cfg->x_dir[i] /= length;
        cfg->y_dir[i] /= length;
    }
    sim->config = cfg;
    return 0;
}
