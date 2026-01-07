#pragma once
#include <silly/common.h>

/*
    General code that gives a base to all simulations.
    Typical simulation must:
    1)Implement "simulation_t" interface
    2)Be somewhat documented regarding its sources(blogs/science papers/etc) and general logic
    3)List accepted arguments
 */
//
// Simulation
//

// Check "simulation_t" below for explanation
#define TARGET_SECTION_NAME "SILLY_EXPOSED"
#define EXPOSED_FUNC __attribute__((section(TARGET_SECTION_NAME)))

typedef struct node_t node_t;
struct simulation_t;
typedef struct simulation_t simulation_t;

typedef i32(*init_sim_pfn_t)(node_t* args,simulation_t* sim);
typedef void(*free_sim_pfn_t)(void* config);
typedef void(*update_sim_pfn_t)(void* config);
typedef void(*render_sim_pfn_t)(void* config,rendering_context_t* ctx);

/*
    Each simulation must implement such interface.
    Appropriate functions must be marked with "EXPOSED_FUNC" macro as program will search for it at runtime.
    All functions must be implemented and tagged or error will occur.
    For example if simulation is called 'test', program will search for:
    test_init
    test_free
    test_update
    test_render

    *_init function must return 0 on success.
    Name of each sim must be unique and less or equal to 35 symbols in size.
    Identifiers in config file can be up to 39 symbols.
*/

struct simulation_t
{
    void* config;

    init_sim_pfn_t init;
    free_sim_pfn_t free;

    update_sim_pfn_t update;
    render_sim_pfn_t render;
};

// Constructs table of functions(FTABLE) marked with "EXPOSED_FUNC" macro for given executable(provide argv[0]) + seeds prng with time(NULL)
// Must be called exactly once
i32 sim_start(const char* executable_path);

// Frees FTABLE
void sim_end();

// iterates FTABLE and prints every function that ends with _init(must be called between sim_start and sim_end)
void print_available_simulations();

// iterates FTABLE and returns pointer to function with given name(must be called between sim_start and sim_end)
void* get_faddr_by_name(const char* name);


//
// Arguments
//

// types of argument node values
typedef enum
{
    UNDEFINED_TYPE = -1,

    REAL32_TYPE,
    STRING_TYPE,
    UINT32_TYPE,

} data_type_e;
/*
    Searches for section in config file with simulation name in brackets.
    If multiple sections with identical names are provided - program selects the first one.
    Example config file:
        [physarum]
        num_agents = 20
        move_speed = 10.2
        out_file = sample
        [maze]
        width = 10
    If simname provided to function is "physarum" arglist would contain:
        "num_agents" node of type UINT32_TYPE,
        "move_speed" of type REAL32_TYPE,
        "out_file" node of type STRING_TYPE.
    Simulations must document expected types of each argument.
    Returns:
     0 - success
    -1 - head/filename/simname is NULL
    -2 - failed to open provided file
    -3 - failed to read from file
    -4 - "simname" section was not found in file
*/
i32 parse_sim_args_from_file(node_t* head,const char* filename,const char* simname);

// Frees linked list of arguments
void free_sim_args(node_t* head);

// Iterates over linked list to find node with hash of the "name".
//  Returns :
//  Numbers from 0 and higher indicate return type in "ptr";
// -1 - node not found
// -2 - node was found but the type is undefined
// -3 - "ptr" argument is NULL
i32 get_arg(node_t* head,const char* name,void* ptr);

// Adds new node after "head" with hash value of "name". If "head" is null - creates independent node
// Value of node is derived based on "type"
// Returns ptr to the new node
node_t* add_arg(node_t* head,const char* name,void* value,data_type_e type);
