#include "world/engine/cache/cache.h"
#include "framework/overlay/overlay.h"
#include "world/loop/visual.h"
#include "utility/kernel/comm.h"
#include <iostream>
#include <thread>
#include <chrono>

// dm me on uc if you need help to add/do something on this source: m4nuuU

int main()
{
    std::cout << skCrypt("[*] Initializing driver...") << std::endl;

    if (!mem::attach(skCrypt("notepad.exe"))) {
        std::cout << skCrypt("[!] Failed to attach to game process") << std::endl;
        std::cin.get();
        return 1;
    }   

    std::cout << skCrypt("[+] Successfully attached to game process") << std::endl;
    std::cout << skCrypt("[+] Base address: 0x") << std::hex << slime::base << std::dec << std::endl;
    std::cout << skCrypt("[+] PEB address: 0x") << std::hex << slime::peb << std::dec << std::endl;

    std::cout << skCrypt("[*] Starting cache system...") << std::endl;
    g_cache_system.start();
    std::cout << skCrypt("[+] Cache system started") << std::endl;

    std::cout << skCrypt("[*] Starting overlay..") << std::endl;
    std::cout << skCrypt("[*] Press INSERT to toggle menu, END to exit") << std::endl;

    ov::ovSetup();

    std::cout << skCrypt("[*] Shutting down..") << std::endl;
    g_cache_system.stop();
    slime::cleanup();

    std::cout << skCrypt("[+] Cleanup complete") << std::endl;

    std::cin.get();

    return 0;
}