#pragma once
#include <initializer_list>
template<class Server,class Handler>
void registerPairingPages(Server& server,Handler page){
 for(const char* path:{"/","/generate_204","/hotspot-detect.html","/connecttest.txt","/ncsi.txt","/fwlink"})server.on(path,HTTP_GET,page);
}
