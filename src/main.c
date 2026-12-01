#include "../include/shell.h"


int main()
{
    char *line;
    char **args;

    printf("Custom Shell\n");

    while (true)
    {
        if (isatty(STDIN_FILENO)) {
            printPrompt();
        }


        line = readLine();

        // readLine returns NULL on EOF, so we stop
        if(line == NULL)
        {
            break;
        }

        // -----------------phase 3----------------------------------------------
        // bool pipeFlag = checkPiping(line);
        if (checkPiping(line))
        {
            executePipe(line);
            continue;
        }

        // -----------------phase 3----------------------------------------------

        // -----------------phase 2----------------------------------------------
        
        bool redirFlag = checkRedirection(line);

        if (redirFlag)
        {
            //this means redirection is present
            executeRedirections(line);
            continue;
        }



        // -----------------phase 2----------------------------------------------
        
        // no pipes or redirection, so split the line into an argv style array
        // args[0] is the command and the array ends with NULL
        args = parseLine(line);

        
        if( args == NULL || args[0] == NULL){

            free(args);

            free(line);
            continue;
        }

        if (checkGlob(args)){
            char **expanded = expandGlob(args);

            if (expanded != NULL){

                for (int i = 0; expanded[i] != NULL; i++){
                    free(expanded[i]);
                }

                free(expanded);
            }
        }


        if(!checkBuiltIn(args[0]))
        {
            executeExternal(args);
        }

        else
        {
            executeInternal(args[0], args);
        }

        free(line);

    }


    return 0;
}


