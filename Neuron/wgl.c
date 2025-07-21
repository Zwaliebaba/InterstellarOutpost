
typedef void (*PROC)();

unsigned int wglMakeCurrent(int hdc, int hglrc) { return 1; }
unsigned int wglDeleteContext(int hglrc) { return 1; }
unsigned int wglCreateContext(int hdc) { return 1; }
PROC wglGetProcAddress(char* string)
{
    extern PROC rglGetProcAddress(char*);
    return rglGetProcAddress(string);
}
