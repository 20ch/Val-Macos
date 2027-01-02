// What is seen before the game when something is missing: the key, and the files of VALORANT.
#pragma once

namespace mac {
    // False: it was opened from the downloads, went to Applications and opened there
    bool settle();
    // True: everything is there, and the game can open. False: it was closed. asked: it is shown even if nothing is missing.
    bool launcher(bool asked);
    // What is done before each opening. Puts what comes with the application in the folder of the player: the ready drills, except the ones that were changed or deleted
    void unpack();
}
