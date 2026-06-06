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
#include<sys/time.h>

#define MAX_EVENTS 100    //events数组的长度
#define MAX_BUF 500
#define MAX_COUNT 50   //最多50个用户同时在线




//用户结构体 --- 保存用户账户信息
struct userattr{        
    char name[100];   //用户名
    //char pwd[9];    //用户密码
    int IsOnline;    //用户是否在线  0表示用户不在线 1表示用户在线
    //int IsUseName;   //用户是否匿名登录 匿名用户跳过用户验证页面直接进入聊天室 0表示账户登录 1表示匿名用户登录
    struct sockaddr_in useraddr; //用户登录客户端的地址信息  用于服务器广播信息
    int socketfd;
};



//聊天室属性结构体 --- 数组
struct roomattr{
    struct userattr userlist[MAX_COUNT];  //用户列表
    int count;              //用户列表长度
    struct epoll_event events[MAX_EVENTS];
    int event_count;
}room;

//设置不挂起等待
void nonblocking(int fd){
    int flag = fcntl(fd,F_GETFL);
    if(flag < 0){
        perror("fcntl GETFL");
    }

    flag |= O_NONBLOCK;

    if(fcntl(fd,F_SETFL,flag) < 0){
        perror("fcntl SETFL");
    }
}

//初始化聊天室列表
void roominit(struct roomattr *room)
{
    //读取用户文件 加载至roomattr  ---- 待添加

    //暂时设置为空 --- 使用匿名登录
    room = malloc(sizeof(struct roomattr));
    room->count = 0;
    room->event_count = 0;
    //用户信息后续添加

}



//根据客户端的登录选项添加新用户至room列表 --- 暂时仅实现匿名登录
void addNewUser(struct roomattr *room,struct sockaddr_in *clientaddr,int *fd)
{
    struct userattr user;

    
    char str[100];
    int randnum = rand();
    snprintf(user.name,sizeof(str),"%d",randnum); //随机匿名用户名称
        user.IsOnline = 1;
        user.useraddr = *clientaddr;
        user.socketfd = *fd;
       
        room->userlist[room->count] = user;
        room->count++;
        room->event_count++;
        
}

//服务端广播信息
void broadcast(int flag,const char *buf,int clientfd)   //flag：1.向除发送信息的所有在线客户端转发信息 2.有新用户上线，发送在线人数信息 3.有用户下线，发送在线人数信息
{
    char * broadbuf = malloc(sizeof(char) * MAX_BUF);
    memset(broadbuf,0,sizeof(char) * MAX_BUF);
    if(flag == 2){        
        snprintf(broadbuf,sizeof(char) * MAX_BUF,"--------用户%s上线,当前在线人数为%d-------\n",room.userlist[room.count-1].name,room.count);
    }
    else if(flag == 3){         //广播用户减少信息
        
        
        for(int i = 0;i < room.count;i++){    
            if(clientfd == room.userlist[i].socketfd ){      //将要下线的客户端连接套结字   
                snprintf(broadbuf,sizeof(char) * MAX_BUF,"--------用户%s下线,当前在线人数为%d--------\n",room.userlist[i].name,room.count-1);
                // username = room.userlist[i].name;
                for(int j = i; j < room.count;j++){          //将该用户的信息从room中删除
                    room.userlist[j] = room.userlist[j+1];
                }
                break;
            }
        }
        room.count--;
        
    }
    else{
        for(int i = 0;i < room.count;i++){     
            if(clientfd == room.userlist[i].socketfd ){      //发送信息的客户端连接套结字   
                snprintf(broadbuf,sizeof(char) * MAX_BUF,"用户%s:",room.userlist[i].name);
                break;
            }
        }
        strcat(broadbuf,buf);
    }

    for(int i = 0;i < room.count;i++){     
        if(clientfd == room.userlist[i].socketfd ){      //发送信息的客户端连接套结字   
            continue;
        }
        else{
            send(room.userlist[i].socketfd,broadbuf,sizeof(char) * MAX_BUF,0);
        }
    }

    free(broadbuf);
}

void Myfree(struct roomattr *room)
{
    room->count = 0;
    room->event_count = 0;   

}

int main(int argc, char const *argv[])
{
    //设置随机数种子
    srand((unsigned short int)time(NULL));

    int listenfd,epfd,clientfd; 
    char * sendbuf = malloc(sizeof(char) * MAX_BUF); 
    char * recvbuf = malloc(sizeof(char) * MAX_BUF);

    //创建套结字
    listenfd = socket(AF_INET,SOCK_STREAM,0);
    if( listenfd < 0){
        perror("socket");
    }

    //配置服务端IP信息
    struct sockaddr_in serveraddr,clientaddr;
    serveraddr.sin_family = AF_INET;
    serveraddr.sin_port = htons(9999);
    inet_pton(AF_INET,"0.0.0.0",&serveraddr.sin_addr.s_addr);
    socklen_t seraddrlen = sizeof(serveraddr);
    
    //绑定服务端
    if(bind(listenfd,(struct sockaddr *)&serveraddr,seraddrlen) < 0){
        perror("bind");
        exit(EXIT_FAILURE);
    }
    
    //设置监听套结字不阻塞
    nonblocking(listenfd);
    
    if(listen(listenfd,100) < 0){
        perror("listen");
    }
    printf("listening\n");

    //创建epoll实例
    epfd = epoll_create1(0);
    if(epfd < 0){
        perror("epoll_create");
    }

    //初始化聊天室属性
    roominit(&room);
    //设置感兴趣事件属性并将listenfd添加至感兴趣列表
    struct epoll_event event;
    event.events = EPOLLIN; //感兴趣事件为有可读数据的socket
    event.data.fd = listenfd;
    if(epoll_ctl(epfd,EPOLL_CTL_ADD,listenfd,&event) < 0){
        perror("listen add to epoll fail");
        exit(EXIT_FAILURE);
    }
    

    

    while(1){

        int nfds;
        nfds = epoll_wait(epfd,room.events,MAX_EVENTS,0);


        for(int i=0; i<nfds; i++){
            if(room.events[i].data.fd == listenfd){      //有新的客户端发起连接请求
                //与新的客户端建立连接
                
                socklen_t clientaddrlen = sizeof(clientaddr);
                clientfd = accept(listenfd,(struct sockaddr *)&clientaddr,&clientaddrlen);
                if(clientfd < 0){
                    perror("accpet");
                    continue;
                }

                //将新建立连接的客户端设置为非阻塞
                nonblocking(clientfd);
                
                //设置新建立连接的客户端套结字epoll属性并添加至events数组中
                struct epoll_event client_event;
                client_event.events = EPOLLIN;
                client_event.data.fd = clientfd;
                epoll_ctl(epfd,EPOLL_CTL_ADD,clientfd,&client_event);
                

                //添加新用户
                addNewUser(&room,&clientaddr,&clientfd);

                //向新用户发送欢迎信息与当前在线人数
                
                memset(sendbuf,0,sizeof(char) * MAX_BUF);
                snprintf(sendbuf,sizeof(char) * MAX_BUF,"---------欢迎用户%s进入聊天室,当前在线人数为%d(退出请输入EOF)--------\n",room.userlist[room.count-1].name,room.count);
                send(clientfd,sendbuf,sizeof(char) * MAX_BUF,0);

                //向其他所有在线客户端发送在线人数增加信息
                broadcast(2,"0",clientfd);

                
            }
            else{           //已经建立起连接的客户端
                //接收来自客户端的信息(聊天信息)，并广播至其他客户端    
                
                int clientfd, count;
                count = 0;
                clientfd = room.events[i].data.fd;       //获取当前客户端的连接套结字
                
                memset(recvbuf,0,sizeof(char) * MAX_BUF);
                
                count = recv(clientfd,recvbuf,sizeof(char) * MAX_BUF,0);  //接收信息
                
                if(!strcmp("EOF\n",recvbuf)){     //用户下线
                    broadcast(3,"0",clientfd);

                    //将该用户所用套结字从epoll中移除
                    epoll_ctl(epfd,EPOLL_CTL_DEL,clientfd,&room.events[i]);
                    room.event_count--;
                    
                }
                else if(count > 0){       //广播信息
                    //printf("client:%s\n",recvbuf);    //测试服务端能否收到客户端发送的信息
                    broadcast(1,recvbuf,clientfd); 
                    count = 0;
                }
                
            }
        }         

        sleep(1);   //防止电脑过热
    }
    //回收资源
    Myfree(&room);
    free(sendbuf);
    free(recvbuf);
    close(listenfd);
    
    return 0;
}
