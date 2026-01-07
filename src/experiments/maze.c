/*
    MAZE GENERATION


    Arguments[name: type - default value,[min,max]]:
        method      : U32 - 0,[0,2]
        rows        : U32 - 100
        cols        : U32 - 100

        bg_color_r  : U32 - 0,[0,255]
        bg_color_g  : U32 - 0,[0,255]
        bg_color_b  : U32 - 0,[0,255]

        wall_color_r  : U32 - 0,[0,255]
        wall_color_g  : U32 - 0,[0,255]
        wall_color_b  : U32 - 0,[0,255]
*/
#include <silly/sim.h>
#include <silly/common.h>
#include <silly/renderer.h>

#include <string.h>
#include <stdlib.h>

#define NORTH (1 << 0)
#define SOUTH (1 << 1)
#define EAST  (1 << 2)
#define WEST  (1 << 3)
#define VISITED (1 << 4)

typedef struct
{
    u32         width;
    u32         height;

    u32 rows;
    u32 cols;
    u8 method;

    u8 bg_color[3];
    u8 wall_color[3];

    u8* grid;
} maze_cfg_t;
EXPOSED_FUNC void maze_free(void* config)
{
    if(!config) return;
    maze_cfg_t* cfg = (maze_cfg_t*)config;
    kfree(cfg->grid);
    kfree(config);
}
EXPOSED_FUNC void maze_update([[maybe_unused]]void* config)
{
    return;
}
 static i32 get_idx(maze_cfg_t* cfg,i32 r,i32 c)
 {
     return r * cfg->cols + c;
 }
EXPOSED_FUNC void maze_render([[maybe_unused]]void* config,[[maybe_unused]]rendering_context_t* ctx)
{
    maze_cfg_t* cfg = (maze_cfg_t*)config;
    u32 cell_w = cfg->width / cfg->cols;
    u32 cell_h = cfg->height / cfg->rows;

    set_pen_color(ctx,cfg->bg_color[0],cfg->bg_color[1],cfg->bg_color[2],255);
    for(u32 i = 0;i < cfg->width * cfg->height * 4;i += 4) PUT_PIXEL_I(ctx,i);

    set_pen_color(ctx,cfg->wall_color[0],cfg->wall_color[1],cfg->wall_color[2],255);
    for (u32 r = 0; r < cfg->rows; r++) {
        for (u32 c = 0; c < cfg->cols; c++) {
            int x1 = c * cell_w;
            int y1 = r * cell_h;
            int x2 = (c == cfg->cols - 1) ? cfg->width - 1 : (c + 1) * cell_w;
            int y2 = (r == cfg->rows - 1) ? cfg->height - 1 : (r + 1) * cell_h;

            u8 cell = cfg->grid[get_idx(cfg, r, c)];

            if (r == 0)
            {
                for (int x = x1; x <= x2; x++) PUT_PIXEL(ctx,x,y1);
            }
            if (c == 0)
            {
                for (int y = y1; y <= y2; y++) PUT_PIXEL(ctx,x1,y);
            }
            if (!(cell & EAST))
            {
                for (int y = y1; y <= y2; y++) PUT_PIXEL(ctx,x2,y);
            }
            if (!(cell & SOUTH))
            {
                for (int x = x1; x <= x2; x++) PUT_PIXEL(ctx,x,y2);
            }
        }
    }
}

static void grid_link(maze_cfg_t* cfg,i32 r1,i32 c1,i32 r2,i32 c2)
{
    int idx1 = get_idx(cfg, r1, c1);
    int idx2 = get_idx(cfg, r2, c2);

    if (r2 < r1)
    {
        cfg->grid[idx1] |= NORTH; cfg->grid[idx2] |= SOUTH;
    }
    else if (r2 > r1)
    {
        cfg->grid[idx1] |= SOUTH; cfg->grid[idx2] |= NORTH;
    }
    else if (c2 > c1)
    {
        cfg->grid[idx1] |= EAST;  cfg->grid[idx2] |= WEST;
    }
    else if (c2 < c1)
    {
        cfg->grid[idx1] |= WEST;  cfg->grid[idx2] |= EAST;
    }
}
static void binary_tree(maze_cfg_t* cfg)
{
    for (u32 r = 0; r < cfg->rows; r++)
    {
        for (u32 c = 0; c < cfg->cols; c++)
        {
            u8 has_north = r > 0;
            u8 has_east  = c < cfg->cols - 1;
            if (has_north && has_east)
            {
                if (rand() % 2 == 0)
                {
                    grid_link(cfg, r, c, r - 1, c);
                }
                else
                {
                    grid_link(cfg, r, c, r, c + 1);
                }
            }
            else if (has_north)
            {
                grid_link(cfg, r, c, r - 1, c);
            }
            else if (has_east)
            {
                grid_link(cfg, r, c, r, c + 1);
            }
        }
    }
}
static void aldous_broder(maze_cfg_t* cfg)
{
    u32 unvisited = cfg->rows * cfg->cols - 1;

    i32 r = rand() % cfg->rows;
    i32 c = rand() % cfg->cols;

    while (unvisited > 0)
    {
        i64 nr = r, nc = c;
        i64 dir = rand() % 4;
        switch(dir)
        {
            case 0 : nr--; break;
            case 1 : nr++; break;
            case 2 : nc++; break;
            default: nc--; break;
        }
        if (nr >= 0 && nr < cfg->rows && nc >= 0 && nc < cfg->cols)
        {
            if (cfg->grid[get_idx(cfg,nr,nc)] == 0)
            {
                grid_link(cfg,r,c,nr,nc);
                unvisited--;
            }
            r = nr; c = nc;
        }
    }
}
static void sidewinder(maze_cfg_t* cfg)
{
    for (u32 r = 0; r < cfg->rows; r++)
    {
        i32 run_start_col = 0;

        for (u32 c = 0; c < cfg->cols; c++)
        {
            u8 at_east_bound = c == cfg->cols - 1;
            u8 at_north_bound = r == 0;
            u8 should_close_out = at_east_bound || (!at_north_bound && (rand() % 2 == 0));

            if (should_close_out)
            {
                if (!at_north_bound)
                {
                    i32 run_width = c - run_start_col + 1;
                    i32 random_col = run_start_col + (rand() % run_width);
                    grid_link(cfg,r,random_col, r - 1, random_col);
                }
                run_start_col = c + 1;
            }
            else
            {
                grid_link(cfg,r,c,r,c + 1);
            }
        }
    }
}
EXPOSED_FUNC i32 maze_init(node_t* args,simulation_t* sim)
{
    if(!sim) return -1;
    maze_cfg_t* cfg = kmalloc(sizeof(maze_cfg_t));
    memset(cfg,0,sizeof(maze_cfg_t));
    u32 temp_u32,err;
    get_arg(args,"res_width",&temp_u32);
    cfg->width  = temp_u32;
    get_arg(args,"res_height",&temp_u32);
    cfg->height = temp_u32;


    err = get_arg(args,"method",&temp_u32);
    cfg->method = err == UINT32_TYPE ? temp_u32 : 0;

    err = get_arg(args,"rows",&temp_u32);
    cfg->rows = err == UINT32_TYPE ? temp_u32 : 100;
    err = get_arg(args,"cols",&temp_u32);
    cfg->cols = err == UINT32_TYPE ? temp_u32 : 100;

    err = get_arg(args,"bg_color_r",&temp_u32);
    cfg->bg_color[0] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;
    err = get_arg(args,"bg_color_g",&temp_u32);
    cfg->bg_color[1] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;
    err = get_arg(args,"bg_color_b",&temp_u32);
    cfg->bg_color[2] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 0;

    err = get_arg(args,"wall_color_r",&temp_u32);
    cfg->wall_color[0] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;
    err = get_arg(args,"wall_color_g",&temp_u32);
    cfg->wall_color[1] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;
    err = get_arg(args,"wall_color_b",&temp_u32);
    cfg->wall_color[2] = err == UINT32_TYPE ? CLAMP(temp_u32,0,255) : 255;

    cfg->grid = kmalloc(cfg->rows * cfg->cols);
    memset(cfg->grid,0,cfg->rows * cfg->cols);

    switch(cfg->method)
    {
        case 0 : binary_tree(cfg); break;
        case 1 : sidewinder(cfg); break;
        case 2 : aldous_broder(cfg); break;
        default: binary_tree(cfg); break;
    }
    sim->config = cfg;
    return 0;
}
