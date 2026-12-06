
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define INIT_ARG_CAPACITY 2
#define PS1 "myshell>"

int parse_input(char *input_line, char **argv, int arg_capacity) {
        if (argv == NULL) {
            perror("malloc");
            free(input_line);
            exit(1);
        }

        char *arg = strtok(input_line, " ");
        int argc = 0;

        while (arg != NULL) {
            if (argc + 1 >= arg_capacity) {
                arg_capacity *= 2;

                char **tmp = realloc(
                    argv,
                    arg_capacity * sizeof(char *)
                );

                if (tmp == NULL) {
                    perror("realloc");
                    free(input_line);
                    free(argv);
                    exit(1);
                }

                argv = tmp;
            }

            argv[argc++] = arg;
            arg = strtok(NULL, " ");
        }

        argv[argc] = NULL;

        if (argc == 0) {
            free(input_line);
            free(argv);
            return -1;
        }
	return 0;
}

int main(void) {
    while (1) {
        char *input_line = NULL;
        size_t input_capacity = 0;
        pid_t child_pid;
        int child_status;

        printf("%s", PS1);
        fflush(stdout);

        // input
        if (getline(&input_line, &input_capacity, stdin) < 0) {
            free(input_line);
            break;
        }

        input_line[strcspn(input_line, "\n")] = '\0';

	// parse input
        int arg_capacity = INIT_ARG_CAPACITY;
        char **argv = malloc(arg_capacity * sizeof(char *));
	if (parse_input(input_line, argv, arg_capacity) < 0) continue;

        // exit
        if (strcmp(argv[0], "exit") == 0) {
            free(input_line);
            free(argv);
            break;
        }

        // fork
        child_pid = fork();

        if (child_pid < 0) {
            perror("fork");
            free(input_line);
            free(argv);
            continue;
        }

        // child process
        if (child_pid == 0) {
            execvp(argv[0], argv);

            perror("");
            _exit(127);
        }

        // parent process
        waitpid(child_pid, &child_status, 0);

        free(input_line);
        free(argv);
    }

    return 0;
}

