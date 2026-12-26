#include "framework/overlay/overlay.h"
#include "world/loop/visual.h"
#include "utility/kernel/comm.h"
#include <iostream>
#include <thread>

int main()
{
    std::cout << "[*] Attaching to cs2.exe..." << std::endl;

    while (!mem::attach("cs2.exe")) {
        std::cout << "[!] Waiting for cs2.exe..." << std::endl;
        Sleep(2000);
    }

    std::cout << "[+] Attached. client.dll base: 0x" << std::hex << slime::base << std::dec << std::endl;

    // Start read thread
    g_readRunning = true;
    std::thread(cs2_read_thread).detach();
    std::cout << "[+] Read thread started" << std::endl;

    std::cout << "[*] Starting overlay... (INSERT = menu, END = exit)" << std::endl;
    ov::ovSetup();

    g_readRunning = false;
    slime::cleanup();

    std::cout << "[+] Shutdown complete" << std::endl;
    std::cin.get();
    return 0;
}
