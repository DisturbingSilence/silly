#include <stdio.h>
#include <threads.h>

#include <silly/renderer.h>
#include <silly/common.h>
#include <silly/sim.h>
#include <SDL3/SDL.h>

int write_bmp(const char* filename,u16 width,u16 height,const u8* pixels)
{
    FILE* fd = fopen(filename, "wb");
    if (!fd) return 0;

    fprintf(fd,"BM");
    u32 header[] =
    {
        14 + 40 + 16 + width * height * 4,
        0,14+40+16,
        40,
        width,
        -height,
        32 << 16 | 1,
        3,
        0,0,0,0,0,
        0x00FF0000, // R
        0x0000FF00, // G
        0x000000FF, // B
        0xFF000000  // A
    };
    fwrite(header, 1, sizeof(header), fd);
    fwrite(pixels, 1, width*height*4, fd);

    fclose(fd);
    return 1;
}
void handle_key_input(i32 key,rendering_context_t* ctx)
{
    switch(key)
    {
        case SDLK_ESCAPE:
            ctx->state_flags &= ~STATE_FLAG_RUNNING;
            break;
        case SDLK_P:
            {
                ctx->state_flags ^= STATE_FLAG_PAUSED;
                SDL_SetWindowTitle(ctx->window,(ctx->state_flags & STATE_FLAG_PAUSED) ? WINDOW_NAME"(paused)" : WINDOW_NAME);
                break;
            }
        case SDLK_S:
            write_bmp("silly.bmp",ctx->width,ctx->height,ctx->back_buffer);
            break;
        case SDLK_1:
            printf("Current frame time:%lf ms,fps:%d:\n",ctx->frame_time * 1000.f,(int)(1.f/ctx->frame_time));
            break;
        case SDLK_2:
        {
            u64 bytes = get_num_allocated_bytes();
            printf("Used memory: b:%lu,kb:%.3f,mb:%.3f\n",bytes,bytes/1024.f,bytes/1024.f/1024.f);
            break;
        }
    };
}
static char* cmd_options[] =
{
    "--help",                "Display help message",
    "--list-sims",           "List available simulations",
    "","",
    "-c  [FILENAME]",       "Provide config file",
    "-s  [NAME]",           "Start simulation with given name",
    "-ws [WIDTH]x[HEIGHT]", "Set window size",
    "-rs [WIDTH]x[HEIGHT]", "Set resolution size for simulation"
};

i32 parse_args(i32 argc,char** argv,simulation_t* sim,node_t* args)
{
    if(!(sim && args)) return -8;
    if(argc <= 1)
    {
        printf("Error occured when parsing cmd args.\nTry %s --help to see a list of available arguments.\n", argv[0]);
        return -8;
    }
    u8 flag = 1;
    i32 index = 1;
    while(flag & 1)
    {
        switch(hash_32(argv[index]))
        {
            // --help
            case 0x7fb28c5c:
                printf("USAGE: %s <OPTION(S)> \nArguments are denoted as [ARG]\n",argv[0]);
                for(u32 i = 0;i < sizeof(cmd_options) / sizeof(char*);i += 2)
                {
                    printf("  %-20s %s\n",cmd_options[i],cmd_options[i + 1]);
                }
                return 0;
            // --list-sims
            case 0xa9757042:
                printf("List of available simulations:\n");
                print_available_simulations();
                return 0;
            // -s [NAME]
            case 0x56cd7211:
            {
                index++;
                if(index >= argc)
                {
                    printf("'-s' expects [NAME].\n");
                    return -9;
                }
                add_arg(args,"sim_name",argv[index],STRING_TYPE);
                // veery questionable code in here
                i32 bufsz = strlen(argv[index]) + 8;
                char* name = kmalloc(bufsz);
                void* func_ptr;
                const char fmt[] = "%s_%s";
                const char* func_postfixes[] = {"init","update","render","free"};
                const void** member_ptrs[] = {(void*)&sim->init,(void*)&sim->update,(void*)&sim->render,(void*)&sim->free};
                for(u32 i = 0;i < sizeof(member_ptrs) / sizeof(void*);i++)
                {
                    snprintf(name,bufsz,fmt,argv[index],func_postfixes[i]);
                    func_ptr = get_faddr_by_name(name);
                    if(!func_ptr)
                    {
                        printf("Could not find '%s' function for '%s' simulation\n",func_postfixes[i],argv[index]);
                        return -10;
                    }
                    *member_ptrs[i] = func_ptr;
                }
                kfree(name);
                index++;
                flag &= ~0b1;
                break;
            }
            // -ws [WIDTH]x[HEIGHT]
            case 0x1f74306a:
                flag |= 0b10;
                [[fallthrough]];
            // -rs [WIDTH]x[HEIGHT]
            case 0x1f676477:
            {
                index++;
                u32 new_width,new_height;
                if(index >= argc || sscanf(argv[index],"%ux%u",&new_width,&new_height) != 2)
                {
                    printf("-%cs expects [WIDTH]x[HEIGHT].\n",flag & 0b10 ? 'w' : 'r');
                    return -9;
                }
                if(flag & 0b10)
                {
                    add_arg(args,"win_width",&new_width,UINT32_TYPE);
                    add_arg(args,"win_height",&new_height,UINT32_TYPE);
                    flag &= ~0b10;
                }
                else
                {
                    add_arg(args,"res_width",&new_width,UINT32_TYPE);
                    add_arg(args,"res_height",&new_height,UINT32_TYPE);
                }
                index++;
                break;
            }
            // -c [FILENAME]
            case 0x66cd8b41:
            {
                index++;
                if(index >= argc)
                {
                    printf("-c expects [FILENAME].\n");
                    return -9;
                }
                add_arg(args,"config_file",argv[index],STRING_TYPE);
                index++;
                break;
            }

            default:
                printf("%s: Invalid arg '%s'\nTry '%s --help' for more information.\n",argv[0],argv[index],argv[0]);
                return -10;
        }
    }
    return index;
}

i32 main(i32 argc,char** argv)
{
    sim_start(argv[0]);

    simulation_t sim;
    node_t* args = add_arg(NULL,"exec_name",argv[0],STRING_TYPE);
    i32 idx = parse_args(argc,argv,&sim,args);
    u32 wn,wh,rw,rh;
    if(get_arg(args,"win_width",&wn) == -1)
    {
        wn = DEFAULT_WIDTH;
        add_arg(args,"win_width",&wn,UINT32_TYPE);
    }
    if(get_arg(args,"win_height",&wh) == -1)
    {
        wh = DEFAULT_HEIGHT;
        add_arg(args,"win_height",&wh,UINT32_TYPE);
    }
    if(get_arg(args,"res_width",&rw) == -1)
    {
        rw = DEFAULT_WIDTH;
        add_arg(args,"res_width",&rw,UINT32_TYPE);
    }
    if(get_arg(args,"res_height",&rh) == -1)
    {
        rh = DEFAULT_WIDTH;
        add_arg(args,"res_height",&rh,UINT32_TYPE);
    }
    if(idx == 0)
    {
        return 0;
    }
    else if(idx < 0)
    {
        return idx;
    }
    char* config_file;

    i32 err = get_arg(args,"config_file",&config_file);
    if(err == STRING_TYPE)
    {
        char* sim_name;
        get_arg(args,"sim_name",&sim_name);
        parse_sim_args_from_file(args,config_file,sim_name);
    }

    rendering_context_t* ctx = create_renderer(wn,wh,rw,rh);
    if(!ctx) return -1;

    Uint64 frame_start,freq = SDL_GetPerformanceFrequency();
    SDL_Event event;

    sim.init(args,&sim);
    free_sim_args(args);

    while(ctx->state_flags & STATE_FLAG_RUNNING)
    {

        frame_start = SDL_GetPerformanceCounter();

        if(!(ctx->state_flags & STATE_FLAG_PAUSED))
        {
            sim.update(sim.config);
            sim.render(sim.config,ctx);
        }

        while(SDL_PollEvent(&event))
        {
            switch(event.type)
            {
                case SDL_EVENT_KEY_UP:
                    handle_key_input(event.key.key,ctx);
                    break;
                case SDL_EVENT_TERMINATING:
                case SDL_EVENT_QUIT:
                    ctx->state_flags &= ~STATE_FLAG_RUNNING;
                    break;
            }
        }
        swap_buffers(ctx);

        ctx->frame_time = (SDL_GetPerformanceCounter() - frame_start) / (double)freq;
    }
    sim.free(sim.config);
    sim_end();
    destroy_renderer(ctx);

}
