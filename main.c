#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#define INIT_ARG_CAPACITY 2
#define INIT_INPUT_CAPACITY 128
#define PS1 "myshell>"

void sigint_handler (int sig) {

}

char *read_line(void) {
	struct termios old_termios;
	struct termios new_termios;

	// get now terminal settings
	if (tcgetattr(STDIN_FILENO, &old_termios) < 0) {
		return NULL;
	}

	new_termios = old_termios;

	// change input mode
	new_termios.c_lflag &= ~(ICANON | ECHO);
	new_termios.c_cc[VMIN] = 1;
	new_termios.c_cc[VTIME] = 0;

	if (tcsetattr(STDIN_FILENO, TCSANOW, &new_termios) < 0) {
		return NULL;
	}

	// allocate input buffer
	size_t capacity = INIT_INPUT_CAPACITY;
	size_t length = 0;

	char *buffer = malloc(capacity);

	if (buffer == NULL) {
		tcsetattr(STDIN_FILENO, TCSANOW, &old_termios);
		return NULL;
	}


	int cursor_pos = 0;
	while (1) {
		char c;
		ssize_t n = read(STDIN_FILENO, &c, 1);

		if (n <= 0) {
			free(buffer);
			buffer = NULL;
			break;
		}

		// Enter
		if (c == '\n' || c == '\r') {
			write(STDOUT_FILENO, "\n", 1);
			break;
		}

		// Ctrl+L
		if (c == 0x0C) {
			write(STDOUT_FILENO, "\033[2J\033[H", 7);
			write(STDOUT_FILENO, PS1, sizeof(PS1) - 1);
			write(STDOUT_FILENO, buffer, length);

			size_t move_back = length - cursor_pos;

			if (move_back > 0) {
				printf("\033[%zuD", move_back);
				fflush(stdout);
			}
			continue;
		}

		// Ctrl+E
		if (c == 0x05) {
			size_t move_forward = length - cursor_pos;
			cursor_pos = length;
			if (move_forward > 0) {
				printf("\033[%zuC", move_forward);
				fflush(stdout);
			}
			continue;
		}

		// Ctrl+A
		if (c == 0x01) {
			size_t move_back = cursor_pos;
			cursor_pos = 0;
			if (move_back > 0) {
				printf("\033[%zuD", move_back);
				fflush(stdout);
			}
		}

		// Ctrl+F
		if (c == 0x06) {
			if (cursor_pos < length) {
				cursor_pos++;
				write(STDOUT_FILENO, "\033[1C", 4);
			}
			continue;
		}

		// Ctrl+B
		if (c == 0x02) {
			if (cursor_pos > 0) {
				cursor_pos--;
				write(STDOUT_FILENO, "\033[1D", 4);
			}
			continue;
		}

		// Backspace & Ctrl+H
		if (c == 0x7F || c == '\b' || c == 0x08) {
			if (length > 0 && cursor_pos > 0) {
				memmove(
						&buffer[cursor_pos - 1],
						&buffer[cursor_pos],
						length - cursor_pos
				       );

				length--;
				cursor_pos--;
				// redraw 
				write(STDOUT_FILENO, "\033[1D", 4);
				write(STDOUT_FILENO, &buffer[cursor_pos],
						length - cursor_pos);

				// delete to end
				write(STDOUT_FILENO, "\033[K", 3);

				// reset cursor pos 
				size_t move_back = length - cursor_pos;

				if (move_back > 0) {
					printf("\033[%zuD", move_back);
				}

				fflush(stdout);
			}
			continue;
		}

		// extend buffer
		if (length + 1 >= capacity) {
			capacity *= 2;

			char *tmp = realloc(buffer, capacity);

			if (tmp == NULL) {
				free(buffer);
				buffer = NULL;
				break;
			}

			buffer = tmp;
		}

		// able to insert char in the middle
		memmove(
				&buffer[cursor_pos + 1],
				&buffer[cursor_pos],
				length - cursor_pos + 1
		       );

		buffer[cursor_pos] = c;

		length++;
		cursor_pos++;

		// redraw after the cursor
		write(STDOUT_FILENO, &buffer[cursor_pos - 1],
				length - cursor_pos + 1);

		// reset cursor pos
		size_t move_back = length - cursor_pos;

		if (move_back > 0) {
			printf("\033[%zuD", move_back);
			fflush(stdout);
		}
	}

	// EOF
	if (buffer != NULL) {
		buffer[length] = '\0';
	}

	// reset settings
	tcsetattr(STDIN_FILENO, TCSANOW, &old_termios);

	return buffer;
}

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
	signal(SIGINT, sigint_handler);
	while (1) {
		char *input_line = NULL;
		pid_t child_pid;
		int child_status;

		// display
		printf("%s", PS1);
		fflush(stdout);

		// input
		if ((input_line = read_line()) == NULL) break;        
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

