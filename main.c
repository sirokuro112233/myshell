#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define CMDSIZE 1024
#define PS1 "myshell>"

int main(void) {
	while (1) {
		char *prompt;
		size_t size = 0;
		ssize_t len;
		pid_t pid;
		int status;

		// display prompt
		printf("%s", PS1);

		// input prompt
		len = getline(&prompt, &size, stdin);
		prompt[strcspn(prompt, "\n")] = '\0';

		// parse propt
		char *command[CMDSIZE];
		char *token = strtok(prompt, " ");
		int count = 0;
		while (token != NULL) {
			command[count++] = token;
			token = strtok(NULL, " ");
		}
		command[count] = NULL;

		// exit
		if (strcmp(command[0], "exit") == 0) {
			exit(0);
		}

		// run command
		pid = fork();	
		
		// if child run command
		if (pid == 0) {
			execvp(command[0], command);
		}

		// wait child process
		wait(&status);
	}

	return 0;
}
