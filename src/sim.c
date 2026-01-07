#include <silly/sim.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

// represents inputs for simulation.
struct node_t
{
    u32 hash;
    union
    {
        char* str;
        float real32;
        u32 uint32;
    } data;
    data_type_e type;

    node_t* next;
};
static ftable_t function_table = {.num_entries = 0};

void* get_faddr_by_name(const char* name)
{
    if(!name) return NULL;

    for(u32 i = 0;i < function_table.num_entries;i++)
    {
        if(strcmp(function_table.names[i],name) == 0)
        {
            return function_table.pointers[i];
        }
    }
    return NULL;
}
i32 sim_start(const char* executable_path)
{
    if(function_table.num_entries != 0)
    {
       LOG_WARNING("Simulation already initialized.\n");
       return -8;
    }

    srand(time(NULL));

    i32 err = get_function_table(executable_path,TARGET_SECTION_NAME,&function_table);
    switch(err)
    {
        case -1:
            LOG_CRITICAL("Failed to get function table.\n");
            break;
        case -2:
            LOG_CRITICAL("Target section not found in executable.\n");
            break;
        case -3:
            LOG_CRITICAL("No symbol table was found.\n");
            break;
        case -4:
            LOG_CRITICAL("Target section exists but has no functions.\n");
            break;
        case -5:
        case -6:
        case -7:
            LOG_CRITICAL("Failed to get base address of executable.\n");
            break;
    }
    return err;
}
void sim_end()
{
    free_function_table(&function_table);
}
void print_available_simulations()
{
    for(u32 i = 0;i < function_table.num_entries;i++)
    {
        char* end = strstr(function_table.names[i],"_init");
        if(end != NULL)
        {
            printf("\t%.*s\n",(i32)(end - function_table.names[i]),function_table.names[i]);
        }
    }
}
i32 parse_sim_args_from_file(node_t* head,const char* filename,const char* simname)
{
    if(!(simname && filename && head)) return -1;
    FILE* fd = fopen(filename,"r");
    if(!fd) return -2;

    fseek(fd,0,SEEK_END);
    u64 file_size = ftell(fd);
    rewind(fd);
    char* raw_data = kmalloc(file_size);
    if(fread(raw_data,1,file_size,fd) != file_size) return -3;
    fclose(fd);

    u64 simname_len = strlen(simname);
    char temp_str[80];
    sprintf(temp_str,"[%s]",simname);

    char* pos = strstr(raw_data,temp_str);
    if(pos == NULL)
    {
        kfree(raw_data);
        return -4;
    }
    u64 start = (pos - raw_data) + simname_len + 3;
    u64 end = file_size;
    pos = strchr(raw_data + start,'[');
    if(pos) end = pos - raw_data;

    u32 temp_u32;
    float temp_float;
    pos = strtok(raw_data + start,"\n");
    while(pos && pos < (raw_data + end))
    {
        if (sscanf(pos,"%39s = %39s",temp_str,temp_str + 40) == 2)
        {
            char* end;
            temp_u32 = strtoul(temp_str + 40,&end,10);
            if (*end == '\0')
            {
                add_arg(head,temp_str,&temp_u32,UINT32_TYPE);
            }
            else
            {
                temp_float = strtof(temp_str + 40,&end);
                if (*end == '\0')
                {
                    add_arg(head,temp_str,&temp_float,REAL32_TYPE);
                }
                else
                {
                    add_arg(head,temp_str,temp_str + 40,STRING_TYPE);
                }
            }
        }
        pos = strtok(NULL,"\n");
    }
    kfree(raw_data);
    return 0;
}
node_t* parse_sim_args(i32 argc,char** argv)
{
    if(argc == 0 || !argv) return NULL;
    node_t* head = NULL;
    node_t* cur;
    node_t* prev;
    i32 index = 0;
    float temp_real;
    char* end_ptr;
    while(index < argc)
    {
        cur = kmalloc(sizeof(node_t));
        cur->hash = hash_32(argv[index]);
        temp_real = strtof(argv[index], &end_ptr);
        if(*end_ptr == '\0')
        {
            cur->type = REAL32_TYPE;
            cur->data.real32 = temp_real;
        }
        else
        {
            cur->type = STRING_TYPE;
            cur->data.str = argv[index];
        }
        index++;
        cur->next = NULL;
        if(head == NULL)
        {
            head = cur;
        }
        else
        {
            prev->next = cur;
        }
        prev = cur;
    }
    return head;
}
void free_sim_args(node_t* head)
{
    node_t* temp;
    while(head != NULL)
    {
        temp = head;
        head = head->next;
        if(temp->type == STRING_TYPE) kfree(temp->data.str);
        kfree(temp);
    }
}
i32 get_arg(node_t* head,const char* name,void* ptr)
{
    if(!ptr) return -3;
    u32 hash = hash_32(name);
    while(head != NULL)
    {
        if(head->hash == hash)
        {
            switch(head->type)
            {
                case REAL32_TYPE:
                    *(float*)ptr = head->data.real32;
                    return head->type;
                case STRING_TYPE:
                    *(char**)ptr = head->data.str;
                    return head->type;
                case UINT32_TYPE:
                    *(u32*)ptr = head->data.uint32;
                    return head->type;
                case UNDEFINED_TYPE:
                    return -2;
            }
        }
        head = head->next;
    }
    return -1;
}
node_t* add_arg(node_t* head,const char* name,void* value,data_type_e type)
{
    if(!value) return NULL;
    node_t* cur = kmalloc(sizeof(node_t));
    cur->hash = hash_32(name);
    cur->type = type;
    cur->next = NULL;
    switch(type)
    {
        case REAL32_TYPE:
            cur->data.real32 = *(float*)value;
            break;
        case UINT32_TYPE:
            cur->data.uint32 = *(u32*)value;
            break;
        case STRING_TYPE:
            cur->data.str = kstrdup((char*)value);
            break;
        default:
            cur->type = UNDEFINED_TYPE;
            break;
    }
    if(head)
    {
        cur->next = head->next;
        head->next = cur;
    }

    return cur;
}
