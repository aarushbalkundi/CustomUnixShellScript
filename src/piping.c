#include "../include/shell.h"
#include <glob.h>

// handles the operators that join commands together:
//   |   pipe: stdout of the left command goes into stdin of the right one
//   &&  run the next command only if the last one succeeded (exit status 0)
//   ||  run the next command only if the last one failed (exit status != 0)
//   ;   run the next command no matter what


// turns the raw status from waitpid() into normal exit code
int decodeStatus(int status)
{
    if (WIFEXITED(status))   
    {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status))
    {
        return 128 + WTERMSIG(status);
    }
    return 1;
}


//helper function to execute a command
// runs one command from the pipeline (one piece between operators) and
// returns its exit status. a piece can still have redirection in it
int execute(char *line)
{
    if (checkRedirection(line))
    {
        return executeRedirections(line);
    }

    char **args = parseLine(line);
    if (args == NULL || args[0] == NULL)
    {
        freeArgs(args);
        return 0;
    }

    int status;
    if (!checkBuiltIn(args[0]))
    {
        status = executeExternal(args);
    }
    else
    {
        // executeInternal returns -1 when it fails (like cd to a bad folder),
        // turn that into a normal exit status so && and || work with built-ins too
        int rc = executeInternal(args[0], args);
        
        if (rc == -1)
            status = 1;
        else
            status = 0;   
    }

    freeArgs(args);
    return status;
}

//gets length of piping operator length
//this is a helper function used in getCommand
// returns 2 for && and ||, 1 for | and ;, and 0 if line doesn't start with an operator
// the two character ones are checked first so || isn't read as two pipes
int operatorLen(const char *line)
{
    if ((line[0] == '&' && line[1] == '&') || (line[0] == '|' && line[1] == '|'))
        return 2;
    if (line[0] == '|' || line[0] == ';')
        return 1;
    return 0;
}

//reads command which appears immediately after a pipe operator within the line
// copies everything up to the next operator that is outside quotes.
// the quotes are kept in the copy, parseLine removes them later.
// returns NULL if there is no command (like "ls |" or "ls | | wc")
char *getCommandAfterPipe(const char *line, size_t *pos)
{
    size_t i = *pos;

    while (line[i] == ' ' || line[i] == '\t')
        i++;

    if (line[i] == '\0' || operatorLen(line + i) > 0)
        return NULL;

    char *command = malloc(strlen(line + i) + 1);
    if (command == NULL)
        return NULL;

    size_t n = 0;
    char quote = 0;

    while (line[i] != '\0')
    {
        char c = line[i];

        if (quote == 0 && operatorLen(line + i) > 0)
            break;

        if (quote == 0 && (c == '\'' || c == '\"'))
            quote = c;
        
        else if (quote != 0 && c == quote)
            quote = 0;

        command[n] = c;
        n++;
        i++;
    }

    command[n] = '\0';
    *pos = i;
    return command;
}


//checks if piping is present
bool checkPiping(const char *line)
{
    bool insideSingleQuote = false;
    bool insideDoubleQuote = false;

    for (size_t i = 0; i < strlen(line); i++)
    {
        if(line[i] == '\'' && !insideDoubleQuote)
        {
            insideSingleQuote = !insideSingleQuote;
        }
        if(line[i] == '\"' && !insideSingleQuote)
        {
            insideDoubleQuote = !insideDoubleQuote;
        }

        if ((line[i] == '|' || line[i] == ';' || (line[i] == '&' && line[i+1] == '&' ) ) && !insideDoubleQuote && !insideSingleQuote)
        {
            // i++;
            // char *command = getCommandAfterPipe(line, &i);
            // printf("Command after pipe = %s\n", command);
            return true;
        }
    }
    return false;
}



// appends pipe type and command after pipe to list
// returns -1 if the list is already full (MAX_PIPES)
int appendPipe(PipeLine *list, PipeOperator type, char *command)
{
    if (list->count >= MAX_PIPES)
    {
        fprintf(stderr, "Error: Cannot have more than 10 Pipes\n");
        free(command);
        return -1;
    }

    list->items[list->count].type = type;
    list->items[list->count].command = command;
    list->count++;
    return 0;
}

//frees everything inside the PipeLine
void freePipe(PipeLine *list)
{
    for (int i = 0; i < list->count; i++)
    {
        free(list->items[i].command);
        list->items[i].command = NULL;
    }
    list->count = 0;
}


// parses through the entire line, checks for piping and if found, adds command and pipe type to list
char *parsePipe(const char *line, PipeLine *list)
{
    size_t len = strlen(line);
    char *clean = malloc(len + 1);

    size_t n = 0;
    bool insideSingleQuote = false;
    bool insideDoubleQuote = false;

    size_t i = 0;
    while (i < len)
    {
        if(line[i] == '\'' && !insideDoubleQuote)
        {
            insideSingleQuote = !insideSingleQuote;
        }
        if(line[i] == '\"' && !insideSingleQuote)
        {
            insideDoubleQuote = !insideDoubleQuote;
        }

        if ((line[i] == '|' || line[i] == ';' || (line[i] == '&' && line[i+1] == '&')) && !insideSingleQuote && !insideDoubleQuote)
        {
            
            PipeOperator type;
            
            if (line[i] == '|' && line[i+1] == '|')
            {
                type = PIPE_OR;
                i+=2;
            }


            else if (line[i] == '|')
            {
                type = PIPE_BASIC;
                i++;
            }

            else if(line[i] == ';')
            {
                type = PIPE_SEQ;
                i++; 
            }

            else
            {
                type = PIPE_AND;
                i+=2;
            }

            char *command = getCommandAfterPipe(line, &i);
            if (command == NULL)
            {
                fprintf(stderr, "Syntax error: No pipe command provided\n");
                free(clean);
                freePipe(list);
                return NULL;
            }

            if (appendPipe(list, type, command) != 0)
            {
                free(clean);
                freePipe(list);
                return NULL;
            }

            continue;
        }

        clean[n] = line[i];
        n++;
        i++;
    }

    clean[n] = '\0';
    return clean;
}

void executePipe(const char *line)
{
    PipeLine list = {0};
    char *first = parsePipe(line, &list);
    if (first == NULL)
    {
        return;
    }          

    if (first[strspn(first, " \t")] == '\0')
    {
        fprintf(stderr, "Syntax error: missing command\n");
        free(first);
        freePipe(&list);
        return;
    }


    
    int total = list.count + 1;
    char *cmds[MAX_PIPES + 1];
    PipeOperator ops[MAX_PIPES + 1];

    cmds[0] = first;
    ops[0] = PIPE_SEQ;
    for (int i = 0; i < list.count; i++)
    {
        cmds[i + 1] = list.items[i].command;
        ops[i + 1] = list.items[i].type;
    }

    int prevRead = -1;
    pid_t pids[MAX_PIPES + 1];
    int numPids = 0;

    int lastStatus = 0;
    bool run = true;   

    for (int k = 0; k < total; k++)
    {
        bool inPipe = (ops[k] == PIPE_BASIC);
        bool piped  = (k + 1 < total && ops[k + 1] == PIPE_BASIC);

        // NEW: a command not joined to the previous one by '|' starts a new group,
        // so this is where && / || / ; decide whether it runs
        if (!inPipe)
        {
            if (ops[k] == PIPE_AND)
            {
                run = (lastStatus == 0);
            }

            else if (ops[k] == PIPE_OR)
            {
                run = (lastStatus != 0);
            }

            else
            {
                run = true;
            }
        }

        if (!run)
        {
            continue;
        } 

        if (!inPipe && !piped)
        {
            lastStatus = execute(cmds[k]);
            continue;
        }

        int fd[2] = {-1, -1};
        if (piped && pipe(fd) == -1)
        {
            perror("pipe");
            lastStatus = 1;
            break;
        }

        fflush(stdout);
        pid_t pid = fork();
        if (pid == -1)
        {
            perror("fork");
            if (piped)
            {
                close(fd[0]);
                close(fd[1]);
            }
            lastStatus = 1; 
            break;
        }

        if (pid == 0)
        {
            //child
            if (inPipe)
            {
                dup2(prevRead, STDIN_FILENO);
                close(prevRead);
            }
            if (piped)
            {
                close(fd[0]);
                dup2(fd[1], STDOUT_FILENO);
                close(fd[1]);
            }

            int status = execute(cmds[k]);
            fflush(stdout);
            _exit(status);
        }

        //parent
        pids[numPids++] = pid;

        if (inPipe)
            close(prevRead);
        if (piped)
        {
            close(fd[1]);
            prevRead = fd[0];
        }
        else
        {
            prevRead = -1;

            for (int i = 0; i < numPids; i++)
            {
                int st;
                waitpid(pids[i], &st, 0);
                if (i == numPids - 1)
                    lastStatus = decodeStatus(st);
            }
            numPids = 0;
        }
    }


    if (prevRead != -1)
        close(prevRead);
    for (int i = 0; i < numPids; i++)
        waitpid(pids[i], NULL, 0);

    free(first);
    freePipe(&list);
}
