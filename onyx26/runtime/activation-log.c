/* Preserve the native fatal description before the process traps. */
extern long write(int, const void *, unsigned long);
extern void *dlsym(void *, const char *);
extern void _os_crash(const char *);
static void activation_crash(const char *message)
{
 static const char prefix[] = "onyx activation fatal: ";
 unsigned long n = 0;
 write(2, prefix, sizeof(prefix)-1);
 if (message) { while (n < 4096 && message[n]) n++; write(2,message,n); }
 write(2,"\n",1);
 void (*original)(const char *) = dlsym((void *)-1, "_os_crash");
 if (original && original != activation_crash) original(message);
 __builtin_trap();
}
__attribute__((used,section("__DATA,__interpose")))
static const struct { const void *replacement, *original; } hook = {
 (const void *)activation_crash, (const void *)_os_crash
};

extern int SecItemCopyMatching(const void *, void **);
extern int snprintf(char *, unsigned long, const char *, ...);
static int keychain_query(const void *query, void **result)
{
 static const char entering[] = "onyx activation keychain: calling Security\n";
 write(2, entering, sizeof(entering)-1);
 /* dyld excludes references in the interposer image from its own tuples. */
 int status = SecItemCopyMatching(query, result);
 char line[96];
 int n = snprintf(line, sizeof(line), "onyx activation keychain status: %d\n", status);
 if (n > 0 && n < (int)sizeof(line)) write(2, line, (unsigned long)n);
 return status;
}
__attribute__((used,section("__DATA,__interpose")))
static const struct { const void *replacement, *original; } keychain_hook = {
 (const void *)keychain_query, (const void *)SecItemCopyMatching
};
