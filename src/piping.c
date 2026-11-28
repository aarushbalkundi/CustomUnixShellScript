#include "../include/shell.h"
#include <glob.h>


//gets length of piping operator length
//this is a helper function used in getCommand
int operatorLen(const char *line)
{
    if ((line[0] == '&' && line[1] == '&') || (line[0] == '|' && line[1] == '|'))
        return 2;
    if (line[0] == '|' || line[0] == ';')
        return 1;
    return 0;
}

//reads command which appears immediately after a pipe operator within the line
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
int appendRedirs(PipeLine *list, PipeOperator type, char *command)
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