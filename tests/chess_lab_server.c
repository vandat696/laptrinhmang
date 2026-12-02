/* Local C HTTP harness for server/chess.c; not the team's production server.
 * Each request replays preset + history, so tabs remain independent. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET LabSocket;
#define LAB_INVALID INVALID_SOCKET
#define lab_close closesocket
#else
#define _POSIX_C_SOURCE 200809L
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <signal.h>
typedef int LabSocket;
#define LAB_INVALID (-1)
#define lab_close close
#endif
#include "../server/minh.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <limits.h>
#define REQUEST_SIZE 16384
#define JSON_SIZE 8192
#define MAX_PLIES 1024
static int append(char *out,size_t cap,size_t *used,const char *format,...)
{
    int n; va_list args;
    if(*used>=cap) return 0;
    va_start(args,format); n=vsnprintf(out+*used,cap-*used,format,args); va_end(args);
    if(n<0 || (size_t)n>=cap-*used) return 0;
    *used+=(size_t)n; return 1;
}
static int send_all(LabSocket sock,const char *bytes,size_t length)
{
    while(length) {
        int n=send(sock,bytes,(int)(length>INT_MAX?INT_MAX:length),0);
        if(n<=0) {
#ifdef _WIN32
            if(n<0 && WSAGetLastError()==WSAEINTR) continue;
#else
            if(n<0 && errno==EINTR) continue;
#endif
            return 0;
        }
        bytes+=n; length-=(size_t)n;
    }
    return 1;
}
static void respond(LabSocket sock,int code,const char *type,const char *body,size_t length)
{
    char header[512];
    const char *reason=code==200?"OK":code==400?"Bad Request":code==404?"Not Found":
        code==405?"Method Not Allowed":code==431?"Request Header Fields Too Large":"Internal Server Error";
    int n=snprintf(header,sizeof(header),"HTTP/1.1 %d %s\r\nContent-Type: %s\r\n"
        "Content-Length: %lu\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
        "Connection: close\r\n\r\n",code,reason,type,(unsigned long)length);
    if(n>0 && (size_t)n<sizeof(header) && send_all(sock,header,(size_t)n))
        (void)send_all(sock,body,length);
}
static void text_error(LabSocket sock,int code,const char *message)
{
    respond(sock,code,"text/plain; charset=utf-8",message,strlen(message));
}
/* Parses only trusted built-in ranks, never FEN supplied over HTTP. */
static ChessPosition position(const char *ranks,int turn,unsigned rights,int ep,unsigned halfmove)
{
    ChessPosition p; int rank=7,file=0;
    memset(&p,0,sizeof(p)); memset(p.board,'.',64);
    p.turn=turn; p.castling=rights; p.en_passant=ep; p.halfmove=halfmove;
    while(*ranks) {
        char c=*ranks++;
        if(c=='/') { --rank; file=0; }
        else if(c>='1' && c<='8') file+=c-'0';
        else {
            if(rank<0 || rank>7 || file<0 || file>7) {
                fputs("Invalid built-in position\n",stderr); exit(1);
            }
            p.board[rank*8+file++]=c;
        }
    }
    return p;
}
static int preset(const char *name,ChessPosition *p)
{
    if(strcmp(name,"initial")==0) chess_init(p);
    else if(strcmp(name,"castle")==0) *p=position("r3k2r/8/8/8/8/8/8/R3K2R",1,15,-1,0);
    else if(strcmp(name,"enpassant")==0) *p=position("4k3/8/8/3pP3/8/8/8/4K3",1,0,43,0);
    else if(strcmp(name,"promotion")==0) *p=position("4k3/P7/8/8/8/8/8/4K3",1,0,-1,0);
    else if(strcmp(name,"pin")==0) *p=position("4r1k1/8/8/8/8/8/4R3/4K3",1,0,-1,0);
    else if(strcmp(name,"mate")==0) *p=position("7k/8/5KQ1/8/8/8/8/8",1,0,-1,0);
    else if(strcmp(name,"stalemate")==0) *p=position("7k/5Q2/6K1/8/8/8/8/8",-1,0,-1,0);
    else if(strcmp(name,"seventyfive")==0) *p=position("7k/8/6K1/8/8/8/8/R7",1,0,-1,149);
    else return 0;
    return 1;
}
static int state_json(const char *scenario,char *history,char *out,size_t capacity)
{
    ChessPosition p; ChessMove moves[256]; ChessStatus status;
    int start_turn,played=0,valid=1,check_square=-1;
    const char *error=""; size_t n,i,used=0; char *current=history;
    if(!preset(scenario,&p)) return 0;
    start_turn=p.turn;
    while(current && *current) {
        char *comma=strchr(current,','); ChessMove move;
        if(comma) *comma='\0';
        if(played>=MAX_PLIES) { valid=0; error="HISTORY_LIMIT"; break; }
        status=chess_status(&p);
        if(status!=CHESS_PLAYING && status!=CHESS_CHECK) { valid=0; error="GAME_OVER"; break; }
        if(!chess_parse_move(current,&move) || !chess_play(&p,move)) {
            valid=0; error="ILLEGAL_MOVE"; break;
        }
        ++played;
        if(comma && !comma[1]) { valid=0; error="BAD_MOVES"; break; }
        current=comma?comma+1:NULL;
    }
    status=chess_status(&p);
    if(chess_in_check(&p,p.turn))
        for(i=0;i<64;++i) if(p.board[i]==(p.turn==1?'K':'k')) check_square=(int)i;
    if(!append(out,capacity,&used,"{\"valid\":%s,\"error\":\"%s\",\"played\":%d,"
        "\"turn\":%d,\"startTurn\":%d,\"status\":%d,\"checkSquare\":%d,\"halfmove\":%u,\"board\":\"",
        valid?"true":"false",error,played,p.turn,start_turn,(int)status,check_square,p.halfmove)) return 0;
    for(i=0;i<64;++i) if(!append(out,capacity,&used,"%c",p.board[i])) return 0;
    if(!append(out,capacity,&used,"\",\"legal\":[")) return 0;
    n=status==CHESS_PLAYING || status==CHESS_CHECK?chess_legal_moves(&p,moves,256):0;
    if(n>256) return 0;
    for(i=0;i<n;++i) {
        ChessMove m=moves[i];
        if(!append(out,capacity,&used,"%s\"%c%c%c%c",i?",":"",
            'a'+m.from%8,'1'+m.from/8,'a'+m.to%8,'1'+m.to/8)) return 0;
        if(m.promotion && !append(out,capacity,&used,"%c",m.promotion)) return 0;
        if(!append(out,capacity,&used,"\"")) return 0;
    }
    return append(out,capacity,&used,"]}");
}
static void api(LabSocket sock,char *query)
{
    const char *scenario="initial"; char *history=NULL,*parameter=query;
    char json[JSON_SIZE];
    while(parameter && *parameter) {
        char *next=strchr(parameter,'&'); if(next) *next='\0';
        if(strncmp(parameter,"scenario=",9)==0) scenario=parameter+9;
        else if(strncmp(parameter,"moves=",6)==0) history=parameter+6;
        else { text_error(sock,400,"Unknown query parameter"); return; }
        parameter=next?next+1:NULL;
    }
    if(!state_json(scenario,history,json,sizeof(json))) {
        text_error(sock,400,"Unknown scenario or invalid state"); return;
    }
    respond(sock,200,"application/json; charset=utf-8",json,strlen(json));
}
static void static_file(LabSocket sock,const char *path)
{
    const char *filename=NULL,*type=NULL; FILE *file; long length; char *body;
    if(strcmp(path,"/")==0 || strcmp(path,"/chess-lab.html")==0) {
        filename="client/chess-lab.html"; type="text/html; charset=utf-8";
    } else if(strcmp(path,"/chess-lab.css")==0) {
        filename="client/chess-lab.css"; type="text/css; charset=utf-8";
    } else if(strcmp(path,"/chess-lab.js")==0) {
        filename="client/chess-lab.js"; type="text/javascript; charset=utf-8";
    } else if(strcmp(path,"/pieces.js")==0) {
        filename="client/pieces.js"; type="text/javascript; charset=utf-8";
    } else if(strcmp(path,"/preview")==0 || strcmp(path,"/chess-desktop-preview.html")==0) {
        filename="output/chess-desktop-preview.html"; type="text/html; charset=utf-8";
    } else { text_error(sock,404,"Not found"); return; }
    file=fopen(filename,"rb");
    if(!file) { text_error(sock,500,"Run this program from the repository root"); return; }
    if(fseek(file,0,SEEK_END)!=0 || (length=ftell(file))<0 || length>1024*1024 || fseek(file,0,SEEK_SET)!=0) {
        fclose(file); text_error(sock,500,"Could not read file"); return;
    }
    body=malloc((size_t)length+1);
    if(!body) { fclose(file); text_error(sock,500,"Out of memory"); return; }
    if(fread(body,1,(size_t)length,file)!=(size_t)length) {
        fclose(file); free(body); text_error(sock,500,"Could not read file"); return;
    }
    fclose(file); respond(sock,200,type,body,(size_t)length); free(body);
}
static void handle(LabSocket sock)
{
    char request[REQUEST_SIZE],method[8],target[8192],version[16]; size_t used=0;
#ifdef _WIN32
    DWORD timeout=3000;
    (void)setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,(const char *)&timeout,sizeof(timeout));
    (void)setsockopt(sock,SOL_SOCKET,SO_SNDTIMEO,(const char *)&timeout,sizeof(timeout));
#else
    struct timeval timeout={3,0};
    (void)setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
    (void)setsockopt(sock,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
#endif
    request[0]='\0';
    while(!strstr(request,"\r\n\r\n")) {
        int count;
        if(used==sizeof(request)-1) { text_error(sock,431,"Request too large"); return; }
        count=recv(sock,request+used,(int)(sizeof(request)-used-1),0);
        if(count<=0) return;
        used+=(size_t)count; request[used]='\0';
    }
    if(sscanf(request,"%7s %8191s %15s",method,target,version)!=3 ||
       (strcmp(version,"HTTP/1.1") && strcmp(version,"HTTP/1.0"))) {
        text_error(sock,400,"Invalid HTTP request"); return;
    }
    if(strcmp(method,"GET")) { text_error(sock,405,"Only GET is supported"); return; }
    if(strncmp(target,"/api/state?",11)==0) api(sock,target+11);
    else if(strcmp(target,"/api/state")==0) api(sock,NULL);
    else static_file(sock,target);
}
static void cleanup_network(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}
int main(int argc,char **argv)
{
    LabSocket listener; struct sockaddr_in address; long port=8020; char *end=NULL;
    if(argc>2) { fputs("Usage: chess_lab_server [port]\n",stderr); return 1; }
    if(argc==2) {
        port=strtol(argv[1],&end,10);
        if(!argv[1][0] || *end || port<1024 || port>65535) {
            fputs("Port must be 1024..65535\n",stderr); return 1;
        }
    }
#ifdef _WIN32
    { WSADATA data; if(WSAStartup(MAKEWORD(2,2),&data)!=0) return 1; }
#else
    signal(SIGPIPE,SIG_IGN);
#endif
    listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(listener==LAB_INVALID) {
        fputs("socket failed\n",stderr); cleanup_network(); return 1;
    }
    memset(&address,0,sizeof(address)); address.sin_family=AF_INET;
    address.sin_addr.s_addr=htonl(INADDR_LOOPBACK); address.sin_port=htons((unsigned short)port);
    if(bind(listener,(struct sockaddr *)&address,sizeof(address))!=0 || listen(listener,16)!=0) {
        fputs("Cannot listen; port may be busy.\n",stderr); lab_close(listener); cleanup_network(); return 1;
    }
    printf("Chess C rule lab: http://127.0.0.1:%ld/\n",port); fflush(stdout);
    for(;;) {
        LabSocket client=accept(listener,NULL,NULL);
        if(client==LAB_INVALID) break;
        handle(client); lab_close(client);
    }
    lab_close(listener); cleanup_network();
    return 0;
}
