//including everything for now, will need to recheck these after completing project
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <glob.h>
#include <fcntl.h>
#include <errno.h>

#define CHAR_LIMIT 1024

#define ARG_LIMIT 20

//if a user needs to use more than 10 redirections in a single command, they need to seek god
#define MAX_REDIRECTIONS 10 
#define MAX_PIPES 50


//types of redirections 
typedef enum {
    IN,       // <  
    OUT,      // >  
    APPEND,   // >>
    ERR       // 2> 
} RedirType;

//pair of redirType and filename
typedef struct {
    RedirType type;
    char *filename;
} Redirection;

//array of pairs of redirType and filename
typedef struct {
    Redirection items[MAX_REDIRECTIONS];
    int count;
} RedirList;

//types of pipes
typedef enum {
    PIPE_BASIC,    // | (pipe stdout to next command's stdin)
    PIPE_AND,      // && (conditional execution - success)
    PIPE_OR,       // || (conditional execution - failure)
    PIPE_SEQ       // ; (sequential execution)
} PipeOperator;
//array of pipe operators and commands

typedef struct {
    PipeOperator type;
    char *command;
} Pipes;

typedef struct{
    Pipes items[MAX_PIPES];
    int count;
} PipeLine;


// input handling functions
void printPrompt();
char *readLine();
char **parseLine(char *line);

//phase 1 internal, external execution and globbing 
int checkBuiltIn(const char *command);
int executeExternal(char **args);
int executeInternal(char *command, char **args);
int checkGlob(char **args);
void freeArgs(char **args);
char **expandGlob(char **args);


//phase 2 IO redirection
bool checkRedirection(const char *line);
int executeRedirections(const char *line);

//phase 3 piping
int decodeStatus(int status);
bool checkPiping(const char *line);
void executePipe(const char *line);