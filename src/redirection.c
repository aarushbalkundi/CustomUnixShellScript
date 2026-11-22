#include "../include/shell.h"
#include <glob.h>


//reads file name which appears immediately after a redirection operator within the command
char *getFilename(const char *line, size_t *pos)
{
    size_t i = *pos;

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



int readRedirs(RedirList *list, RedirType type, char *filename)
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

//frees everything inside the redirList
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

        if ((line[i] == '>' || line[i] == '<') && !insideSingleQuote && !insideDoubleQuote)
        {
            
            RedirType type;

            if (line[i] == '<')
            {
                type = IN;
                i++;
            }

            else if (i + 1 < len && line[i] == '>' && line[i-1] == '2')
            {
                type = ERR;
                i += 2;
            }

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

            char *name = getFilename(line, &i);
            if (name == NULL)
            {
                fprintf(stderr, "Syntax error: No filename provided\n");
                free(clean);
                freeRedirs(list);
                return NULL;
            }

            if (readRedirs(list, type, name) != 0)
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




int applyRedirs(const RedirList *list)
{
    for (int k = 0; k < list->count; k++)
    {
        char *name = list->items[k].filename;
        int fd, target;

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




void executeRedirections(const char *line)
{
    RedirList list = {0};

    char *clean = parseRedirections(line, &list);
    if (clean == NULL)
        return;                         /* error already printed, list already freed */

    char **args = parseLine(clean);
    if (args == NULL || args[0] == NULL)
    {
        fprintf(stderr, "Error: no command given\n");
        free(args);
        free(clean);
        freeRedirs(&list);
        return;
    }

    fflush(stdout);                     /* so buffered text isn't duplicated by fork */

    pid_t pid = fork();
    if (pid < 0)
    {
        perror("fork");
    }
    else if (pid == 0)
    {
        /* child */
        if (applyRedirs(&list) != 0)
            _exit(1);                   /* don't run the command if a redirect failed */

        if (!checkBuiltIn(args[0]))
            executeExternal(args);
        else
            executeInternal(args[0], args);

        fflush(stdout);                 /* push out builtin output before exiting */
        _exit(0);
    }
    else
    {
        /* parent */
        int status;
        waitpid(pid, &status, 0);
    }

    free(args);                         /* free exactly as you do in main for normal commands */
    free(clean);
    freeRedirs(&list);
}