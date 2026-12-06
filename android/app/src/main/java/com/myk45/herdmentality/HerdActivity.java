package com.myk45.herdmentality;

import org.libsdl.app.SDLActivity;

/** Hosts the native game (libmain.so) in a fullscreen landscape SDL surface. */
public class HerdActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL2", "main"};
    }
}
