#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define INPUT_BUFFER    1024
#define TOKEN_BUFFER    64
#define DELIMITERS      " \t\r\n\a"
#define MAX_HIST        100

/* ─── History ─── */
static char *cmd_history[MAX_HIST];
static int  hist_len = 0;

void push_history(char *entry)
{
    if (hist_len == MAX_HIST) {
        free(cmd_history[0]);
        int j;
        for (j = 0; j < MAX_HIST - 1; j++)
            cmd_history[j] = cmd_history[j + 1];
        hist_len--;
    }
    cmd_history[hist_len++] = strdup(entry);
}

/* ─── Built-in declarations ─── */
int cmd_cd(char **argv);
int cmd_help(char **argv);
int cmd_exit(char **argv);
int cmd_pwd(char **argv);
int cmd_echo(char **argv);
int cmd_hist(char **argv);
int cmd_env(char **argv);

static char *cmd_names[] = { "cd", "help", "exit", "pwd", "echo", "history", "env" };

static int (*cmd_table[])(char **) = {
    cmd_cd, cmd_help, cmd_exit,
    cmd_pwd, cmd_echo, cmd_hist, cmd_env
};

static int num_builtins(void)
{
    return sizeof(cmd_names) / sizeof(cmd_names[0]);
}

/* ─── Built-in implementations ─── */
int cmd_cd(char **argv)
{
    if (!argv[1]) {
        fprintf(stderr, "shell: cd requires a path argument\n");
        return 1;
    }
    if (chdir(argv[1]) != 0)
        perror("shell: cd");
    return 1;
}

int cmd_help(char **argv)
{
    printf("Mini Shell\n");
    printf("Enter a command and press Enter.\n");
    printf("Available built-ins:\n");

    int k;
    for (k = 0; k < num_builtins(); k++)
        printf("  %s\n", cmd_names[k]);

    printf("For other programs, refer to their man pages.\n");
    return 1;
}

int cmd_exit(char **argv)
{
    return 0;
}

int cmd_pwd(char **argv)
{
    char path[INPUT_BUFFER];
    if (getcwd(path, sizeof(path)))
        printf("%s\n", path);
    else
        perror("shell: pwd");
    return 1;
}

int cmd_echo(char **argv)
{
    int idx = 1;
    while (argv[idx]) {
        printf("%s", argv[idx]);
        if (argv[idx + 1]) printf(" ");
        idx++;
    }
    printf("\n");
    return 1;
}

int cmd_hist(char **argv)
{
    if (hist_len == 0) {
        printf("History is empty.\n");
        return 1;
    }
    int n;
    for (n = 0; n < hist_len; n++)
        printf("  %d  %s\n", n + 1, cmd_history[n]);
    return 1;
}

extern char **environ;

int cmd_env(char **argv)
{
    char **var = environ;
    while (*var) printf("%s\n", *var++);
    return 1;
}

/* ─── Process launcher ─── */
int spawn_process(char **argv)
{
    pid_t child;
    int   st;

    child = fork();

    if (child == 0) {
        if (execvp(argv[0], argv) == -1)
            perror("shell");
        exit(EXIT_FAILURE);
    } else if (child < 0) {
        perror("shell: fork");
    } else {
        do {
            waitpid(child, &st, WUNTRACED);
        } while (!WIFEXITED(st) && !WIFSIGNALED(st));
    }
    return 1;
}

/* ─── Dispatcher ─── */
int dispatch(char **argv)
{
    if (!argv[0]) return 1;

    int i;
    for (i = 0; i < num_builtins(); i++)
        if (strcmp(argv[0], cmd_names[i]) == 0)
            return cmd_table[i](argv);

    return spawn_process(argv);
}

/* ─── Input reader ─── */
char *read_input(void)
{
    int   cap = INPUT_BUFFER, pos = 0, ch;
    char *buf = malloc(cap);

    if (!buf) {
        fprintf(stderr, "shell: memory error\n");
        exit(EXIT_FAILURE);
    }

    for (;;) {
        ch = getchar();

        if (ch == EOF)  exit(EXIT_SUCCESS);
        if (ch == '\n') { buf[pos] = '\0'; return buf; }

        buf[pos++] = (char)ch;

        if (pos >= cap) {
            cap += INPUT_BUFFER;
            buf  = realloc(buf, cap);
            if (!buf) {
                fprintf(stderr, "shell: memory error\n");
                exit(EXIT_FAILURE);
            }
        }
    }
}

/* ─── Tokenizer ─── */
char **tokenize(char *line)
{
    int    cap = TOKEN_BUFFER, pos = 0;
    char **toks = malloc(cap * sizeof(char *));
    char  *tok, **backup;

    if (!toks) {
        fprintf(stderr, "shell: memory error\n");
        exit(EXIT_FAILURE);
    }

    tok = strtok(line, DELIMITERS);
    while (tok) {
        toks[pos++] = tok;

        if (pos >= cap) {
            cap    += TOKEN_BUFFER;
            backup  = toks;
            toks    = realloc(toks, cap * sizeof(char *));
            if (!toks) {
                free(backup);
                fprintf(stderr, "shell: memory error\n");
                exit(EXIT_FAILURE);
            }
        }
        tok = strtok(NULL, DELIMITERS);
    }
    toks[pos] = NULL;
    return toks;
}

/* ─── Main loop ─── */
void run_shell(void)
{
    char  *line;
    char **tokens;
    int    running;

    do {
        printf("> ");
        line = read_input();

        if (line[0] != '\0')
            push_history(line);

        tokens  = tokenize(line);
        running = dispatch(tokens);

        free(line);
        free(tokens);
    } while (running);
}

int main(int argc, char **argv)
{
    run_shell();

    int i;
    for (i = 0; i < hist_len; i++)
        free(cmd_history[i]);

    return EXIT_SUCCESS;
}
