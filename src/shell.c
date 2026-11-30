// #include "shell.h"
#include "../include/shell.h"
#include <glob.h>

// core phase 1 functions: prompt, reading input, splitting a line into
// arguments, glob expansion, and running built-in and external commands

//made this print current working directory instead of just myshell-->
void printPrompt()
{
    char cwd[1024];
    getcwd(cwd, sizeof(cwd));
    printf("%s", cwd);
    printf("-->");
    // printf("myshell--> ");
    fflush(stdout);
}

// checks if the line has a quote that was opened but never closed
bool hasOpenQuote(const char *line)
{
    char quote = 0;

    for (size_t i = 0; line[i] != '\0'; i++)
    {
        if (quote == 0 && (line[i] == '\'' || line[i] == '\"'))
        {
            quote = line[i];
        }
        else if (quote != 0 && line[i] == quote)
        {
            quote = 0;
        }
    }
    return quote != 0;
}

// reads one command from stdin and returns it as a malloc'd string
// (the caller has to free it). returns NULL on EOF.
char *readLine()
{
    size_t size = CHAR_LIMIT;
    char *line = malloc(size);
    if (line == NULL) {
        exit(1);
    }

    if (fgets(line, CHAR_LIMIT, stdin) == NULL) {
        free(line);
        return NULL;
    }

    // if a quote is still open, keep reading lines until it closes (like bash does)
    while (hasOpenQuote(line))
    {
        size_t len = strlen(line);
        char *bigger = realloc(line, size + CHAR_LIMIT);
        if (bigger == NULL)
        {
            break;
        }
        line = bigger;
        size += CHAR_LIMIT;

        printf("> ");
        fflush(stdout);

        if (fgets(line + len, CHAR_LIMIT, stdin) == NULL)
        {
            break;
        }
    }

    // remove only the last \n, the ones inside quotes need to stay
    size_t len = strlen(line);
    if (len > 0 && line[len - 1] == '\n')
    {
        line[len - 1] = '\0';
    }
    return line;
}

// both the array and each string are malloc'd, free them with freeArgs()
char **parseLine(char *line)
{
    if (line == NULL)
    {
        return NULL;
    }

    char **args = malloc((ARG_LIMIT + 1) * sizeof(char *));

    if (args == NULL)
    {
        return NULL;
    }    

    int numArgs = 0;
    size_t i = 0;

    while (line[i] != '\0' && numArgs < ARG_LIMIT)
    {
        while (line[i] == ' ' || line[i] == '\t')
        {
            i++;
        }

        if (line[i] == '\0')
        {
            break;
        }

        char *token = malloc(strlen(line + i) + 1);
        if (token == NULL)
        {
            args[numArgs] = NULL;
            freeArgs(args);
            return NULL;
        }

        size_t n = 0;
        char quote = 0;

        while (line[i] != '\0')
        {
            char c = line[i];

            if (quote == 0 && (c == ' ' || c == '\t'))
            {
                break;
            }                                 // unquoted space ends the token

            if (quote == 0 && (c == '\'' || c == '\"'))
            {
                quote = c;
            }
                
            else if (quote != 0 && c == quote)
            {
                quote = 0;
            }

            else
            {
                if (quote != 0 && c == '*')
                {
                    c = '\x01';
                }
                else if (quote != 0 && c == '?') 
                {
                    c = '\x02';
                }
                else if (quote != 0 && c == '[')
                {
                    c = '\x03';
                }

                token[n] = c;
                n++;
            }
            

            i++;
        }

        token[n] = '\0';
        args[numArgs++] = token;
    }

    args[numArgs] = NULL;
    return args;
}

// returns 1 if the command is one the shell handles itself, 0 if not
int checkBuiltIn(const char *command)
{
    const char *builtins[] = {"exit", "cd", "pwd", "history", NULL};

    for (int i = 0; i<4; i++)
    {
        if (strcmp(builtins[i], command) == 0)
        {
            return 1;
        }
    }
    return 0;
}


void unmaskGlob(char **args)
{
    for (int i = 0; args[i] != NULL; i++)
    {
        for (char *p = args[i]; *p != '\0'; p++)
        {
            if (*p == '\x01')
            {
                *p = '*';
            }

            else if (*p == '\x02') 
            {
                *p = '?';
            }

            else if (*p == '\x03')
            {
                *p = '[';
            } 
        }
    }
}


// returns 1 if any argument (not the command itself) has an unquoted *, ? or [
int checkGlob(char **args)
{
    if(args == NULL){
        return 0;
    }

    for(int i = 1; args[i] != NULL; i++){
        if(strchr(args[i], '*') != NULL || strchr(args[i], '?') != NULL || strchr(args[i], '[') != NULL){
            return 1;
        }
    }
    return 0;

}

char **expandGlob(char **args)
{
    if(args == NULL){
        return NULL;
    }

    size_t totalArgs = 0;

    for(int i = 0; args[i] != NULL; i++){
        if(i >0 && (strchr(args[i], '*') != NULL || strchr(args[i], '?') != NULL || strchr(args[i], '[') != NULL)){

            glob_t globBuff = {0};

            if(glob(args[i], GLOB_NOCHECK, NULL, &globBuff) != 0){
                globfree(&globBuff);
                return NULL;
            }


            totalArgs += globBuff.gl_pathc;
            globfree(&globBuff);
        }
        else{
            totalArgs++;
        }

    }

    char **resultArgs = malloc((totalArgs + 1) * sizeof(char *));

    if(resultArgs == NULL){

        return NULL;
    }
    resultArgs[0] = NULL;


    size_t index = 0;
    // fill in the new array
    // resultArgs[index] is set to NULL after every add so freeArgs() works
    for(int i = 0; args[i] != NULL; i++){
        if (i > 0 && (strchr(args[i], '*') != NULL || strchr(args[i], '?') != NULL || strchr(args[i], '[') != NULL)){
            glob_t globBuff = {0};


            if(glob(args[i], GLOB_NOCHECK, NULL, &globBuff) != 0){
                globfree(&globBuff);
                freeArgs(resultArgs);
                return NULL;
            }

            // copy each matched filename (gl_pathv) into our own array
            for(size_t j = 0; j < globBuff.gl_pathc; j++){
                resultArgs[index] = malloc(strlen(globBuff.gl_pathv[j]) + 1);
                if(resultArgs[index] == NULL){

                    globfree(&globBuff);

                    freeArgs(resultArgs);

                    return NULL;
                }
                strcpy(resultArgs[index], globBuff.gl_pathv[j]);
                index++;
                resultArgs[index] = NULL;
            }
            globfree(&globBuff);
        }
        else{
            resultArgs[index] = malloc(strlen(args[i]) + 1);
            if(resultArgs[index] == NULL){
                freeArgs(resultArgs);
                return NULL;
            }
            strcpy(resultArgs[index], args[i]);
            index++;
            resultArgs[index] = NULL;
        }
    }

    resultArgs[index] = NULL;
    return resultArgs;



}

// runs a program that is not a built-in (ls, echo, grep)
// returns the command's exit status (0 = success), which the && and || 
int executeExternal(char **args)
{

    if (checkGlob(args) == 0)
    {
        pid_t pid = fork();
        if (pid < 0)
        {
            perror("Failed to fork");
            return 1;
        }

        if (pid == 0)
        {
            //child process
            unmaskGlob(args);
            execvp(args[0], args);
            if (errno == ENOENT)
            {
                fprintf(stderr, "myshell: %s: command not found\n", args[0]);
            }
            else
            {
                perror("myshell");
            }
            _exit(127);


        }
        else
        {
            //parent process
            int status;
            int result = 1;
            if(waitpid(pid, &status, 0) == -1)
            {
                perror("child did not return");
            }
            else
            {
                result = decodeStatus(status);
            }
            return result;
        }
    }
    else
    {
        char **resultArgs = expandGlob(args);

        if(resultArgs == NULL){
            printf("Failed to expand glob\n");
            return 1;
        }
        pid_t pid = fork();
        if (pid < 0){
            perror("Failed to fork");
            freeArgs(resultArgs);
            return 1;
        }

        if (pid == 0){
            unmaskGlob(args); 
            execvp(resultArgs[0], resultArgs);
            if (errno == ENOENT)
            {
                fprintf(stderr, "myshell: %s: command not found\n", resultArgs[0]);
            }
            else
            {
                perror("myshell");
            }
            _exit(127); 
        }
        int status;
        int result = 1;
        if(waitpid(pid, &status, 0) == -1)
        {
            perror("child did not return");
        }
        else
        {
            result = decodeStatus(status);    
        }
        freeArgs(resultArgs);
        return result;

    }
}

// runs the built-in commands inside the shell process (no fork)
// returns -1 if cd fails, otherwise 1
int executeInternal(char *command, char **args){
    if (strcmp(command, "exit") == 0)
    {
        printf("Farewell\n");
        exit(0);
    }

    else if (strcmp(command, "cd") == 0)
    {
        char *path = args[1];
        if(path == NULL)
        {
            path = getenv("HOME");
        }
        if (chdir(path) != 0)
        {
            printf("path does not exist:%s  ", path);
            return -1;
        }
    }

    else if(strcmp(command, "pwd") == 0)
    {
        char cwd[1024];
        getcwd(cwd, sizeof(cwd));
        printf("%s\n", cwd);
        return 1;
    }

    return 1;
}

void freeArgs(char **args)
{
    if (args == NULL)
        return;

    for (int i = 0; args[i] != NULL; i++)
    {
        free(args[i]);
    }

    free(args);
}