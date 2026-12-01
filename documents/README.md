# Authors:
- Aarush Balkundi
- Varun Chandan Rao Ramshetti
- Richard Appia

# CustomUnixShellScript
Works exactly like bash


# Instructions for compilation and execution:
- Navigate to the CustomUnixShellScript directory (main directory of the project).
- To build and compile, run "make all"
- To execute, run "make run"
- To clean up remnant obj files, run "make clean"
- For help, run "make help"


# Phase - 1 : Internal, external function execution and Globbing expansion:
Covered mainly in shell.c. 
Relevant functions used:
- readLine() :  reads input buffer, strips the tailing \n character and returns clean line
- parseLine() : takes clean line as input, and returns character array where arr[0] is the command and subsequent elements are arguments used for the command
    - For example, ls -a -l will return ["ls", "-a", "-l"]
- executeExternal() : Executes a command if it is an external command. Uses fork() and execvp() to do so.
- executeInternal() : executes a command if it is an internal command. This includes:
    - cd
    - pwd
    - exit
- checkGlob() and expandGlob() : used for checking and expanding wild card characters such as *, ? and []


# Phase - 2 : Input / Output Redirection:
Responsible for handling input or output redirections (for eg: echo "Hello" > file.txt). 
Covered mainly in redirection.c
Maintains a list of redirection operators(>, >>, <, 2>) and corresponding filenames declared in the header file.
Relevant functions used:
- checkRedirection() : Detects if redirection operators are used in command (also accounts for quotation marks)
- parseRedirections() : Parses through the command, checks for redirection and if found, adds filename and redirection type to list of redirections
- applyRedirs() : applies dup2() to redirect input or output to the corresponding file given based on the redirection operator used
- executeRedirections() : Uses all of the above functions to iteratively go through the redirlist and apply redirections and execute the commands


# Phase -3 Piping:
Responsible for handling pipes (for eg: ls -a | wc). 
Covered mainly in piping.c
Maintains a list of pipe operators(|, ||, &&, ;) and corresponding commands declared in the header file.
Relevant functions used:
- checkPiping() : Detects if Pipe operators are used in the command (accounts for quotation marks, similar to phase 2)
- parsePipe() : Parses through the command, checks for pipes and if found, adds pipe operator and subsequent command to pipe list
- executePipe() : Uses all of the above functions to go through the created pipe list and apply piping operators as called
