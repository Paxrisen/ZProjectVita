/* Werkzeug-Test: prueft Compiler, vitaGL (Fixed-Function wie in Z.exe) und SDL2_mixer. START beendet. */
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <vitaGL.h>
int main(int argc, char **argv) {
    (void)argc; (void)argv;
    vglInitExtended(0, 960, 544, 8 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    SDL_Init(SDL_INIT_AUDIO);
    Mix_OpenAudio(22050, AUDIO_S16SYS, 1, 2048);
    /* Z rechnet intern mit 320x200 */
    const float v[] = {160, 20, 40, 180, 280, 180};
    float r = 0;
    for (;;) {
        SceCtrlData p;
        sceCtrlPeekBufferPositive(0, &p, 1);
        if (p.buttons & SCE_CTRL_START) break;
        glViewport(0, 0, 960, 544);
        glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 320, 200, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glTranslatef(160, 120, 0); glRotatef(r, 0, 0, 1); glTranslatef(-160, -120, 0);
        r += 1;
        glClearColor(0.1f, 0.1f, 0.15f, 1); glClear(GL_COLOR_BUFFER_BIT);
        glColor4f(0.9f, 0.2f, 0.1f, 1);
        glEnableClientState(GL_VERTEX_ARRAY);
        glVertexPointer(2, GL_FLOAT, 0, v);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        vglSwapBuffers(GL_FALSE);
    }
    sceKernelExitProcess(0);
    return 0;
}
