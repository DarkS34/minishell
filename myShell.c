#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "parser.h"

typedef struct {
  pid_t pid;
  char *buffLine;
  short jobNumber;
} BackgroundJob;

#define MAX_BACKGROUND_JOBS 10

tline *line;
BackgroundJob backgroundJobs[MAX_BACKGROUND_JOBS];
int numBackgroundJobs = 0;

// Helper functions

void checkCommand() { // Checks that the command exists as an executable and is not a built-in command
  int k;
  for (k = 0; k < line->ncommands; k++) {
    char *command = line->commands[k].argv[0];
    if ((line->commands[k].filename == NULL) && strcmp(command, "exit") != 0 &&
        strcmp(command, "cd") != 0 && strcmp(command, "umask") != 0 &&
        strcmp(command, "jobs") != 0 && strcmp(command, "fg") != 0) {
      printf("%s: command not found.\n", command);
    }
  }
}

void redirectInput() { // Redirects standard input from a file
  int file;
  file = open(line->redirect_input, O_RDONLY);

  if (file == -1) {
    fprintf(stderr, "Error reading file %s\n", line->redirect_input);
    exit(1);
  }
  dup2(file, STDIN_FILENO);
  close(file);
}

void redirectOutput() { // Redirects standard output to a file (setting read and write permissions if it is created)
  int file;
  mode_t mode = S_IRUSR | S_IWUSR;

  file = open(line->redirect_output, O_CREAT | O_WRONLY | O_TRUNC, mode);

  if (file == -1) {
    fprintf(stderr, "Error opening output redirection file %s\n",
            line->redirect_output);
    exit(1);
  }
  if (chmod(line->redirect_output, mode) != 0) {
    fprintf(stderr,
            "Failed to set permissions on output redirection file %s\n",
            line->redirect_output);
    exit(1);
  }
  dup2(file, STDOUT_FILENO);
  close(file);
}

void redirectError() { // Redirects standard error to a file (setting read and write permissions if it is created)
  int file;
  mode_t mode = S_IRUSR | S_IWUSR;

  file = open(line->redirect_error, O_CREAT | O_WRONLY | O_TRUNC, mode);

  if (file == -1) {
    fprintf(stderr, "Error opening error redirection file %s\n",
            line->redirect_error);
    exit(1);
  }
  if (chmod(line->redirect_error, mode) != 0) {
    fprintf(stderr,
            "Failed to set permissions on error redirection file %s\n",
            line->redirect_error);
    exit(1);
  }

  dup2(file, STDERR_FILENO);
  close(file);
}

void printMshandDir() { // Prints the command prompt to the terminal (msh:~<path>$)
  char cwd[1024];
  char *directory;
  if (getcwd(cwd, sizeof(cwd)) != NULL) {
    directory = malloc(strlen("\x1b[32mmsh:~\x1b[0m") + strlen("\x1b[34m") +
                       strlen(cwd) + strlen("\x1b[0m") + 3);

    if (directory != NULL) {
      strcpy(directory, "\x1b[32mmsh:~\x1b[0m");
      strcat(directory, "\x1b[34m");
      strcat(directory, cwd);
      strcat(directory, "\x1b[0m");
      strcat(directory, "$ ");

      printf("%s", directory);

      free(directory);
    } else {
      fprintf(stderr, "Error: could not allocate memory.\n");
    }
  } else {
    perror("Error getting the current directory");
  }
}

void rearrangeBgJobs(int pidTerm) { // Removes a background process from the backgroundJobs structure and reorders the list if needed
    int i,j;
    for (i = 0; i < numBackgroundJobs; i++) {
    if (backgroundJobs[i].pid == pidTerm) {
      free(backgroundJobs[i].buffLine);
      for (j = i; j < numBackgroundJobs - 1; j++) {
        backgroundJobs[j] = backgroundJobs[j + 1];
      }
      numBackgroundJobs--;
      break;
    }
  }
}

void bgHandler() { // Checks for finished background processes and reports them on the terminal
  pid_t pidTerminated;
  int status;

  while ((pidTerminated = waitpid(-1, &status, WNOHANG)) > 0) {
    rearrangeBgJobs(pidTerminated);

    if (WIFEXITED(status)) {
      printf("\nProcess with pid: [%d] finished (exit code: %d)\n",
             pidTerminated, WEXITSTATUS(status));
      printMshandDir();
    } else if (WIFSIGNALED(status)) {
      printf("\nProcess with pid: [%d] terminated by signal %d\n", pidTerminated,
             WTERMSIG(status));
    }
  }
}

void addBackgroundJob(pid_t pid, char *commandBuffer) { // Adds a background process to the backgroundJobs structure if there is enough room
  if (numBackgroundJobs < MAX_BACKGROUND_JOBS) {
    backgroundJobs[numBackgroundJobs].pid = pid;
    backgroundJobs[numBackgroundJobs].buffLine =
        malloc(strlen(commandBuffer) + 1);  // Dynamic memory allocation
    strcpy(backgroundJobs[numBackgroundJobs].buffLine, commandBuffer);
    backgroundJobs[numBackgroundJobs].jobNumber = numBackgroundJobs+1;
    numBackgroundJobs++;
  } else {
    fprintf(stderr, "Maximum number of background jobs reached.\n");
  }
}

void sigintHandler(int sig) { // Prints a newline and the custom prompt, then flushes the output buffer so it is shown immediately
  (void)sig;
  printf("\n");
  printMshandDir();
  fflush(stdout);
}

// Main program

int main(void) {
  char buf[1024];
  printMshandDir();

  // Initial signal handling
  signal(SIGINT, sigintHandler);
  signal(SIGTSTP, SIG_IGN);

  // Main minishell loop
  while (fgets(buf, 1024, stdin)) {
    // CHECK FOR EMPTY LINE
    if (strcmp(buf, "\n") == 0) {  
      printMshandDir();
      bgHandler();
      continue;
    }

    line = tokenize(buf);

    // CHECK BACKGROUND PROCESSES
    bgHandler();

    // SIGINT SIGNAL HANDLING (CTRL+C)
    signal(SIGINT, sigintHandler);

    // CHECK THAT THE COMMAND EXISTS
    checkCommand();

    // COMMAND: EXIT
    if (strcmp(line->commands[0].argv[0], "exit") == 0) {
      exit(0);
    }

    // COMMAND: CD
    if (strcmp(line->commands[0].argv[0], "cd") == 0) {
      char *directory = line->commands[0].argv[1];
      if (line->ncommands == 1){
        if (line->commands[0].argc == 1) {
          chdir(getenv("HOME"));
        } else if (line->commands[0].argc == 2) {
          if (chdir(directory) != 0) {
            perror("Error changing directory");
          }
        } else {
          printf("Wrong number of parameters");
        }
      } else {
        printf("The cd command cannot be run together with other commands\n");
        printMshandDir();
        continue;
      }
    }

    // COMMAND: JOBS
    if (strcmp(line->commands[0].argv[0], "jobs") == 0) {
      for (int i = 0; i < numBackgroundJobs; i++) {
        printf("[%d] \t Running \t %s", backgroundJobs[i].jobNumber, backgroundJobs[i].buffLine);
      }
    }

    // COMMAND: FG
    if (strcmp(line->commands[0].argv[0], "fg") == 0) {
      int i, targetPid, secondArg;
      if (numBackgroundJobs > 0) {
        if (line->commands->argc==1){ // FG WITHOUT ARGUMENTS
          targetPid = backgroundJobs[0].pid;
          printf("%s\n",backgroundJobs[0].buffLine);
          waitpid(targetPid,NULL,0);
          rearrangeBgJobs(targetPid);
        }else if (line->commands->argc==2){ // FG WITH 1 ARGUMENT
          secondArg = atoi(line->commands->argv[1]);
          for (i = 0; i < numBackgroundJobs; i++){
            if(backgroundJobs[i].jobNumber==secondArg){
              targetPid = backgroundJobs[i].pid;
              printf("%s\n",backgroundJobs[i].buffLine);
            }
          }
          waitpid(targetPid,NULL,0);
          rearrangeBgJobs(targetPid);
        }else{
          perror("Wrong number of arguments\n");
        }
      } else {
        perror("There are no background processes\n");
      }
    }

    // COMMAND: UMASK
    if (strcmp(line->commands[0].argv[0], "umask") == 0) {
      if (line->commands[0].argc == 1) {
        mode_t current_mask = umask(0);
        umask(current_mask);
        printf("%04o\n", current_mask);
      } else if (line->commands[0].argc == 2) {
        int octal = strtol(line->commands[0].argv[1], NULL, 8);
        mode_t mask = (mode_t)octal;
        umask(mask);
      } else {
        perror("Wrong number of parameters");
      }
    }

    if (line->ncommands == 1) {  // IF THERE IS ONLY ONE (1) COMMAND
      pid_t pid;
      
      pid = fork();
      if (pid == -1) {
        fprintf(stderr, "Fork failed: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
      } else if (pid == 0) {
        signal(SIGINT, SIG_DFL);

        // INPUT REDIRECTION
        if (line->redirect_input != NULL) {
          redirectInput();
        }
        // OUTPUT REDIRECTION
        if (line->redirect_output != NULL) {
          redirectOutput();
        }
        // ERROR REDIRECTION
        if (line->redirect_error != NULL) {
          redirectError();
        }
        
        execvp(line->commands[0].filename, line->commands[0].argv);
        perror("Error running the command");
        exit(EXIT_FAILURE);
      } else {
        if (!line->background) {
          waitpid(pid, NULL, 0);
          signal(SIGINT, sigintHandler);
        } else {
          signal(SIGINT, sigintHandler);
          addBackgroundJob(pid, buf);
          printf("[%d] %d\n", numBackgroundJobs, pid);
        }
      }
    } else if (line->ncommands == 2) {  // IF THERE ARE TWO (2) COMMANDS
      int pipes[2];
      pid_t firstCommandPid;
      pid_t secondCommandPid;

      if (pipe(pipes) == -1) {
        fprintf(stderr, "Failed to create pipe: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
      }

      firstCommandPid = fork();

      if (firstCommandPid == -1) {
        fprintf(stderr, "Fork failed: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
      } else if (firstCommandPid == 0) {
        // INPUT REDIRECTION
        if (line->redirect_input != NULL) {
          redirectInput();
        }

        close(pipes[0]);
        dup2(pipes[1], STDOUT_FILENO);
        close(pipes[1]);

        execvp(line->commands[0].filename, line->commands[0].argv);

        perror("Error running the first command");
        exit(EXIT_FAILURE);
      } else {
        close(pipes[1]);
        
        secondCommandPid = fork();

        if (secondCommandPid == -1) {
          fprintf(stderr, "Fork failed: %s\n", strerror(errno));
          exit(EXIT_FAILURE);
        } else if (secondCommandPid == 0) {
          // OUTPUT REDIRECTION
          if (line->redirect_output != NULL) {
            redirectOutput();
          }
          // ERROR REDIRECTION
          if (line->redirect_error != NULL) {
            redirectError();
          }

          dup2(pipes[0], STDIN_FILENO);
          close(pipes[0]);

          execvp(line->commands[1].filename, line->commands[1].argv);

          perror("Error running the second command");
          exit(EXIT_FAILURE);
        } else {
          close(pipes[0]);

          if (!line->background) {  // FOREGROUND
            waitpid(firstCommandPid, NULL, 0);
            waitpid(secondCommandPid, NULL, 0);
          } else {  // BACKGROUND
            waitpid(firstCommandPid, NULL, 0);
            addBackgroundJob(secondCommandPid, buf);
            printf("[%d] %d\n", numBackgroundJobs, secondCommandPid);
          }
        }
      }
    } else {  // IF THERE ARE MORE THAN 2 COMMANDS
      pid_t commandPid;
      int i, j;

      // ALLOCATE MEMORY FOR AN ARRAY OF PIPES
      int **pipes = (int **)malloc((sizeof(int *) * line->ncommands-1));

      // ALLOCATE MEMORY FOR THE READ AND WRITE ENDS OF EACH PIPE
      for (j = 0; j < line->ncommands - 1; j++) {
        // Allocate memory for the input and output of each pipe.
        pipes[j] = (int *)malloc(sizeof(int) * 2);
        // Create the pipes.
        if (pipe(pipes[j]) == -1) {
          fprintf(stderr, "Failed to create pipe: %s\n", strerror(errno));
          exit(EXIT_FAILURE);
        }
      }

      // CREATE A CHILD PROCESS FOR EACH COMMAND
      for (i = 0; i < line->ncommands; i++) {
        commandPid = fork();

        if (commandPid == -1) {
          fprintf(stderr, "Fork failed: %s\n", strerror(errno));
          exit(EXIT_FAILURE);
        } else if (commandPid == 0) {
          if (i == 0) {  // FIRST COMMAND
            if (line->redirect_input != NULL) {// If there is input redirection
              redirectInput();
            }

            close(pipes[i][0]); // Close the read end of the next pipe
            dup2(pipes[i][1], STDOUT_FILENO); // Redirect output to the write end of the next pipe
            close(pipes[i][1]); // Close the write end of the next pipe

            execvp(line->commands[i].filename, line->commands[i].argv); // Run the command

            fprintf(stderr, "Error running the first command\n");
            exit(EXIT_FAILURE);
          } else if (i != 0 && i != line->ncommands - 1) {    // MIDDLE COMMAND
            close(pipes[i - 1][1]); // Close the write end of the previous pipe
            close(pipes[i][0]); // Close the read end of the next pipe

            dup2(pipes[i - 1][0], STDIN_FILENO); // Redirect input from the read end of the previous pipe
            close(pipes[i - 1][0]); // Close the read end of the previous pipe

            dup2(pipes[i][1], STDOUT_FILENO); // Redirect output to the write end of the next pipe
            close(pipes[i][1]); // Close the write end of the next pipe

            execvp(line->commands[i].filename, line->commands[i].argv); // Run the command

            fprintf(stderr, "Error running command number %d\n", i);
            exit(EXIT_FAILURE);
          } else {  // LAST COMMAND
            if (line->redirect_output != NULL) { // If there is output redirection
              redirectOutput();
            }
            if (line->redirect_error != NULL) { // If there is error redirection
              redirectError();
            }

            close(pipes[i - 1][1]); // Close the write end of the previous pipe

            dup2(pipes[i - 1][0], STDIN_FILENO); // Redirect input from the read end of the previous pipe
            close(pipes[i - 1][0]); // Close the read end of the previous pipe

            execvp(line->commands[i].filename, line->commands[i].argv); // Run the command

            fprintf(stderr, "Error running the last command\n");
            exit(EXIT_FAILURE);
          }
        } else {
          if (i != line->ncommands - 1) { // If it is not the last command
            close(pipes[i][1]); // Close the write end of the next pipe
          }
          if (!line->background) { // If it is NOT a background command
            waitpid(commandPid, NULL, 0); 
          } else { // If it is a background command
            if (i != line->ncommands - 1) { // If it is not the last command
              waitpid(commandPid, NULL, 0);
            } else { // If it is the last command
              addBackgroundJob(commandPid, buf);
              printf("[%d] %d\n", numBackgroundJobs, commandPid);
            }
          }
        }
      }
      free(pipes); // Free the memory of the pipe array
    }

    printMshandDir();
  }

  return 0;
}