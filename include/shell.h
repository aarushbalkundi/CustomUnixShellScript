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

#define CHAR_LIMIT 1024

#define ARG_LIMIT 20

//if a user needs to use more than 10 redirections in a single command, they need to seek god
#define MAX_REDIRECTIONS 10 

//checks if redirection is used within a command
#define REDIR_FLAG 0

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


// input handling functions
void printPrompt();
char *readLine();
char **parseLine(char *line);


int checkBuiltIn(const char *command);
void executeExternal(char **args);
int executeInternal(char *command, char **args);
int checkGlob(char **args);
void freeArgs(char **args);
char **expandGlob(char **args);


//phase 2
bool checkRedirection(const char *line);
void executeRedirections(const char *line);