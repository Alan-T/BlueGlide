/* Use the normal Microsoft CRT entry point so /GS initialization runs first. */
extern void start(void);

int __stdcall WinMain(void *instance, void *previous, char *command, int show)
{
    (void)instance;
    (void)previous;
    (void)command;
    (void)show;
    start();
    return 0;
}
