#include "../include/shell.h"
#include <glob.h>
#include <sys/stat.h>

// redirection.c (phase 2)
// handles <, >, >> and 2>


//reads file name which appears immediately after a redirection operator within the command
char *getFilename(const char *line, size_t *pos)
{
    size_t i = *pos;

    // skip spaces between the operator and the filename (> out.txt)
    while (line[i] == ' ' || line[i] == '\t')
        i++;

    // nothing after redirection, return null
    if (line[i] == '\0' || line[i] == '<' || line[i] == '>')
        return NULL;

    char *name = malloc(strlen(line + i) + 1);

    size_t n = 0;
    int quote = 0;

    while (line[i] != '\0')
    {
        char c = line[i];

        //end filename
        // an unquoted space or another operator means the filename is done,
        // which is how echo test>out.txt<in.txt still splits correctly
        if (quote == 0 && (c == ' ' || c == '\t' || c == '<' || c == '>'))
        {
            break;
        }

        //inside quotes
        if (quote == 0 && (c == '\'' || c == '\"'))
        {    
            quote = c;
        }

        //outside quotes
        else if (quote != 0 && c == quote)
        {
            quote = 0;
        }
        
        //normal filename character
        else
        {
            name[n] = c;
            n++;
        }

        i++;
    }

    name[n] = '\0';
    *pos = i;
    return name;
}


// appends redirection type and file name to list
// returns -1 if the list is already full (MAX_REDIRECTIONS)
int appendRedirs(RedirList *list, RedirType type, char *filename)
{
    if (list->count >= MAX_REDIRECTIONS)
    {
        fprintf(stderr, "Error: Cannot have more than 10 redirections\n");
        free(filename);
        return -1;
    }

    list->items[list->count].type = type;
    list->items[list->count].filename = filename;
    list->count++;
    return 0;
}

// frees everything inside the redirList
// the list itself is a local variable, only the filenames were malloc'd
void freeRedirs(RedirList *list)
{
    for (int i = 0; i < list->count; i++)
    {
        free(list->items[i].filename);
        list->items[i].filename = NULL;
    }
    list->count = 0;
}


//checks if redirection is present
bool checkRedirection(const char *line)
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

        if ((line[i] == '>' || line[i] == '<') && !insideDoubleQuote && !insideSingleQuote)
        {
            return true;
        }
    }
    return false;

}


// parses through the entire line, checks for redirection and if found, adds filename and redirection type to list
char *parseRedirections(const char *line, RedirList *list)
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

        if ((line[i] == '>' || line[i] == '<' || line[i] == '2') && !insideSingleQuote && !insideDoubleQuote)
        {
            
            RedirType type;
            

            //need to deal with this case individually for error redirection
            // a 2 is only special when it is followed by >, otherwise it's just
            // a normal character (like in file2.txt)
            if (line[i] == '2')
            {
                if (i + 1 < len && line[i] == '2' && line[i+1] == '>')
                {
                    type = ERR;
                    i += 2;
                    char *name = getFilename(line, &i);
                    if (name == NULL)
                    {
                        fprintf(stderr, "Syntax error: No filename provided\n");
                        free(clean);
                        freeRedirs(list);
                        return NULL;
                    }
                    
                    if (appendRedirs(list, type, name) != 0)
                    {
                        free(clean);
                        freeRedirs(list);
                        return NULL;
                    }
                    continue;
                }
                else
                {
                    clean[n] = line[i];
                    n++;
                    i++;
                    continue;        
                }
    
            }
            // figure out which operator this is and skip past it
            if (line[i] == '<')
            {
                type = IN;
                i++;
            }

            // >> has to be checked before > or we'd read it as two > operators
            else if (i + 1 < len && line[i+1] == '>')
            {
                type = APPEND;
                i += 2;
            }

            else
            {
                type = OUT;
                i++;
            }
            
            // read the filename that comes after the operator
            char *name = getFilename(line, &i);
            if (name == NULL)
            {
                fprintf(stderr, "Syntax error: No filename provided\n");
                free(clean);
                freeRedirs(list);
                return NULL;
            }

            if (appendRedirs(list, type, name) != 0)
            {
                free(clean);
                freeRedirs(list);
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

int createParentDirectories(const char *filepath){
    char path[strlen(filepath) + 1];
    strcpy(path, filepath);

    for (int i = 1; path[i] != '\0'; i++)
    {
        if (path[i] == '/')
        {
            path[i] = '\0';

            if (mkdir(path, 0755) == -1 && errno != EEXIST)
            {
                perror("mkdir");
                return -1;
            }

            path[i] = '/';
        }
    }

    return 0;
}




// checks which redirection operation is used and applies dup2() accordingly
// this only runs in the child process, so the shell's own stdin/stdout are
// never changed. redirections are applied left to right, so if there are two
// > the last one wins 
int applyRedirs(const RedirList *list)
{
    for (int k = 0; k < list->count; k++)
    {
        char *name = list->items[k].filename;
        int fd, target;

        if (list->items[k].type != IN){
        
            if (createParentDirectories(name) != 0)
            {
                return -1;
            }
        }


        if (list->items[k].type == IN)
        {
            fd = open(name, O_RDONLY);
            target = STDIN_FILENO;
        }

        else if (list->items[k].type == OUT)
        {
            fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            target = STDOUT_FILENO;
        }

        else if (list->items[k].type == APPEND)
        {
            fd = open(name, O_WRONLY | O_CREAT | O_APPEND, 0644);
            target = STDOUT_FILENO;
        }

        else if (list->items[k].type == ERR)
        {
            fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            target = STDERR_FILENO;
        }
        
        if (fd < 0)
        {
            perror("Error with file opening");
            return -1;
        }

        if (dup2(fd, target) < 0)
        {
            perror("Error with dup2");
            close(fd);
            return -1;
        }

        close(fd);
    }
    return 0;
}



// actual execution of the command with redirections happens here
// pulls the redirections out of the line then parses the rest into args
// -> fork -> child applies the redirections and runs the command
// parent waits and returns the exit status
int executeRedirections(const char *line)
{
    RedirList list = {0};

    char *clean = parseRedirections(line, &list);
    if (clean == NULL)
    {
        return 1;                       
    }

    char **args = parseLine(clean);
    if (args == NULL || args[0] == NULL)
    {
        fprintf(stderr, "No command given\n");
        free(args);
        free(clean);
        freeRedirs(&list);
        return 1;
    }

    // flush before fork so anything still in the stdout buffer
    fflush(stdout);
    
    int result = 1;

    pid_t pid = fork();
    
    if (pid < 0)
    {
        perror("fork");
    }

    else if (pid == 0)
    {
        //child
        if (applyRedirs(&list) != 0)
        {
            _exit(1);
        }

        int rc;
        if (!checkBuiltIn(args[0]))
        {
            rc = executeExternal(args);
        }
        else
        {
            rc = (executeInternal(args[0], args) == -1);
        }

        fflush(stdout);
        _exit(rc);
    }

    else
    {
        //parent
        int status;
        if (waitpid(pid, &status, 0) != -1)
        {
            result = decodeStatus(status);
        }
    }

    free(args);
    free(clean);
    freeRedirs(&list);
    return result;
}

