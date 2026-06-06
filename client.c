#include<stdio.h>
#include<pthread.h>
#include<fcntl.h>
#include<sys/types.h>
#include<sys/socket.h>
#include<arpa/inet.h>
#include<netinet/in.h>
#include<stdlib.h>
#include<string.h>
#include<sys/epoll.h>
#include<sys/eventfd.h>
#include<unistd.h>

#define MAX_BUF 500
#define MAX_EVENTS 50

void nonblocking(int fd)
{
    int flag = fcntl(fd,F_GETFL);
    if(flag < 0){
        perror("fcntl GETFL");
    }

    flag |= O_NONBLOCK;

    if(fcntl(fd,F_SETFL,flag) < 0){
        perror("fcntl SETFL");
    }
}


int main(int argc, char const *argv[])
{
    int epfd,clientfd,temp,nfds;
    clientfd = socket(AF_INET,SOCK_STREAM,0);
    if(clientfd < 0){
        perror("socket");
    }

    struct sockaddr_in serveraddr;
    socklen_t serveraddrlen = sizeof(serveraddr);
    serveraddr.sin_family = AF_INET;
    serveraddr.sin_port = htons(9999);
    inet_pton(AF_INET,"0.0.0.0",&serveraddr.sin_addr.s_addr);

    temp = connect(clientfd,(struct sockaddr *)&serveraddr,serveraddrlen);
    if(temp < 0){
        perror("connect");
        printf("连接服务器失败\n");
        exit(EXIT_FAILURE);
    }

    epfd = epoll_create1(0);
    if(epfd < 0){
        perror("epoll_create1 fail");
        exit(EXIT_FAILURE);
    }

    
    char * recvbuf = malloc(sizeof(char) * MAX_BUF);
    memset(recvbuf,0,sizeof(char) * MAX_BUF);
    char * sendbuf = malloc(sizeof(char) * MAX_BUF);
    memset(sendbuf,0,sizeof(char) * MAX_BUF);
    
    
    nonblocking(clientfd);
    nonblocking(STDIN_FILENO);
    temp = 0;
    while(1){

        int sendcount = 0,recvcount = 0;
       
        recvcount = recv(clientfd,recvbuf,sizeof(char) * MAX_BUF,0);
        sendcount = read(STDIN_FILENO,sendbuf,sizeof(char) * MAX_BUF);
        

        
            
        if(recvcount > 0){    //服务端发送信息时 ---- 有需要接收的信息
            write(STDOUT_FILENO,recvbuf,sizeof(char) * MAX_BUF);
            memset(recvbuf,0,sizeof(char) * MAX_BUF);
        }
        if(sendcount > 0){                                   //终端有输入 ----- 有需要发送的信息
                
            int re = 0;
            re = send(clientfd,sendbuf,sizeof(char) * MAX_BUF,0);
            if(re < 0){
                perror("发送信息失败");
                continue;
            }
            if(!strcmp("EOF\n",sendbuf)){         //输入EOF表示客户端即将退出
                shutdown(clientfd,SHUT_WR);
                close(clientfd);
                printf("正在退出聊天室\n");
                exit(EXIT_SUCCESS);
            }                                            
        }
     
        sleep(1);   //防止电脑过热
    }

    free(recvbuf);
    free(sendbuf);
    return 0;
}
