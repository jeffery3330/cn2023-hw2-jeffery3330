#include<stdio.h>
#include<stdlib.h>
#include<string.h>
#include<sys/socket.h>
#include<arpa/inet.h>
#include<sys/ioctl.h>
#include<net/if.h>
#include<unistd.h> 
#include <sys/select.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <ctype.h>
#include <dirent.h> 
#include <assert.h>
#include "init.h"
#define _GNU_SOURCE

#define PORT 8080
#define ERR_EXIT(a){ perror(a); exit(1); }
#define BUFFER_SIZE 1024

int get_id_by_name(const table *t, char *name){
    for(int i = 0; i < t->size; i++){
        if(strcmp(t->name[i], name) == 0)
            return i;
    }
    return -1;
}

int read_line(int __fd, char *__buf, size_t __nbytes){
    int __offset = 0;
    while(__offset < __nbytes-2 && read(__fd, __buf+__offset, 1) > 0 && __buf[__offset] != '\n'){
        __offset++;
    }
    __buf[__offset+1] = '\0';
    return __offset;
}

void read_method(client *c){
    if(read_line(c->conn_fd, c->r->content_buffer, BUFFER_SIZE) == 0){
        c->r->method = QUIT;
        return;
    }
    char *ptr = c->r->content_buffer;
    while(*ptr!=' ')
        ptr++;
    *ptr = '\0';
    fprintf(stderr, "method = %s\n", c->r->content_buffer);
    c->r->method = get_id_by_name(&method_table, c->r->content_buffer);
    ptr++;
    while(*ptr==' ')
        ptr++;
    c->r->route = (char *)malloc(sizeof(char)*(strlen(ptr)+1));
    memcpy(c->r->route, ptr, strlen(ptr)+1);
    ptr = c->r->route;
    while(*ptr!=' ')
        ptr++;
    *ptr = '\0';
    fprintf(stderr, "route = %s\n", c->r->route);
    return;
}

void read_header(client *c){
    if(c->r->method == QUIT)
        return;
    int id;
    char *ptr;
    while(read_line(c->conn_fd, c->r->content_buffer, BUFFER_SIZE) > 2){
        ptr = c->r->content_buffer;
        while(*ptr!=':')
            ptr++;
        *ptr = '\0';
        id = get_id_by_name(&header_table, c->r->content_buffer);
        ptr++;
        while(isspace(*ptr))
            ptr++;
        c->r->header[id] = (char *)malloc(sizeof(char)*(strlen(ptr)+1));
        memcpy(c->r->header[id], ptr, strlen(ptr)+1);
    }
    return;
}

void write_tag(int fd, int route, int i){
    DIR *d;
    struct dirent *dir;
    char *subpath;
    switch(route){
        case _file_:
        subpath = "file";
        d = opendir("web/files");
        break;
        case _video_:
        subpath = "video";
        d = opendir("web/videos");
        break;
        case _video_v:
        assert(1!=1);
        return;
    }
    if(d){
        while ((dir = readdir(d)) != NULL) 
            if(dir->d_name[0]!='.')
                dprintf(fd, "<tr><td><a href=\"/api/%s/%s\">%s</a></td></tr>", subpath, dir->d_name, dir->d_name);
        closedir(d);
    }

    return;
}

void handle_get(client *c){
    int file_fd, route_id;
    const char *filename;

    if((route_id = get_id_by_name(&route_table, c->r->route)) == _favicon)
        return;

    filename = find(root, c->r->route)->path;

    if((file_fd = open(filename, O_RDONLY)) == -1){
        dprintf(c->conn_fd, "%s", NotFound);
        return;
    }

    const char **tags = get_tags_by_route[route_id];

    int response_fd = creat("response", S_IRUSR | S_IWUSR);

    const char *tag;
    char *tag_start, *tag_end, *buffer_end;
    size_t tag_len, bytes_read = read(file_fd, c->r->content_buffer, BUFFER_SIZE);
    for(int i = 0; route_id!=-1 && tags[i] != NULL; i++){
        tag = tags[0];
        tag_len = strlen(tag)*sizeof(char);
        while((tag_start = memmem(c->r->content_buffer, BUFFER_SIZE, tag, tag_len)) == NULL){
            write(response_fd, c->r->content_buffer, bytes_read<BUFFER_SIZE/2? bytes_read : BUFFER_SIZE/2);
            memcpy(c->r->content_buffer,  c->r->content_buffer+BUFFER_SIZE/2, BUFFER_SIZE/2);
            bytes_read = read(file_fd, c->r->content_buffer+BUFFER_SIZE/2, BUFFER_SIZE/2);
        }
        tag_end = tag_start + tag_len;
        buffer_end = c->r->content_buffer + bytes_read;
        write(response_fd, c->r->content_buffer, (int)(tag_start - c->r->content_buffer));
        write_tag(response_fd, route_id, i);
        write(response_fd, tag_end, buffer_end-tag_end);
        bytes_read = read(file_fd, c->r->content_buffer, BUFFER_SIZE);
    }


    while(bytes_read == BUFFER_SIZE){
        write(response_fd, c->r->content_buffer, bytes_read);
        bytes_read = read(file_fd, c->r->content_buffer, BUFFER_SIZE);
    }
    write(response_fd, c->r->content_buffer, bytes_read);

    struct stat file_stat;
    fstat(response_fd, &file_stat);
    off_t file_size = file_stat.st_size;

    dprintf(c->conn_fd, "HTTP/1.1 200 OK\r\n"
                        "Server: CN2023Server/1.0\r\n"
                        "Content-Type: text/html\r\n"
                        "Content-Length: %ld\r\n"
                        "\r\n", file_size);

    close(response_fd);
    response_fd = open("response", S_IRUSR | S_IWUSR);

    while((bytes_read = read(response_fd, c->r->content_buffer, BUFFER_SIZE)) == BUFFER_SIZE){
        write(c->conn_fd, c->r->content_buffer, bytes_read);
    }
    write(c->conn_fd, c->r->content_buffer, bytes_read);
    return;
}

void to_DASH(){
    system("DASH.sh");
}

void handle_post(client *c){
    int remaining = atoi(c->r->header[Content_Length]);
    char boundary[BUFFER_SIZE] = "\r\n--";
    strcpy(boundary+4, split(c->r->header[Content_Type], "=")[1]);
    size_t bytes_read = 0;

    char *boundary_position = NULL;
    bytes_read += read_line(c->conn_fd, c->r->content_buffer, BUFFER_SIZE);
    bytes_read += read_line(c->conn_fd, c->r->content_buffer, BUFFER_SIZE);

    struct stat dir = {0};
    if(stat("web/files", &dir) == -1)
    {
        mkdir("web/files", 0755);
        fprintf(stderr, "created directory testdir successfully! \n");
    }

    char **line = split(c->r->content_buffer, ";");
    char **filename = split(line[2], "\"");
    char route[BUFFER_SIZE], path[BUFFER_SIZE];
    snprintf(route, BUFFER_SIZE, "/api/file/%s", filename[1]);
    snprintf(path, BUFFER_SIZE, "web/files/%s", filename[1]);
    int file_fd = creat(path, S_IRUSR | S_IWUSR);
    add(root, route, path);
    bytes_read += read_line(c->conn_fd, c->r->content_buffer, BUFFER_SIZE);
    bytes_read += read_line(c->conn_fd, c->r->content_buffer, BUFFER_SIZE);
    int boundary_len = strlen(boundary);       //

    // read(c->conn_fd, c->r->content_buffer, BUFFER_SIZE);
    // while((boundary_position = memmem(c->r->content_buffer, BUFFER_SIZE, boundary, boundary_len)) == NULL){
    //     memcpy(c->r->content_buffer,  c->r->content_buffer+BUFFER_SIZE/2, BUFFER_SIZE/2);
    //     read(c->conn_fd, c->r->content_buffer+BUFFER_SIZE/2, BUFFER_SIZE/2);
    // }

    // write(file_fd, boundary_position+strlen(boundary), c->r->content_buffer+BUFFER_SIZE-boundary_position-strlen(boundary));
    int temp;
    bytes_read += (temp = read(c->conn_fd, c->r->content_buffer, BUFFER_SIZE));
    while((boundary_position = memmem(c->r->content_buffer, BUFFER_SIZE, boundary, boundary_len)) == NULL){
        write(1, c->r->content_buffer, temp);
        write(file_fd, c->r->content_buffer, BUFFER_SIZE/2);
        memcpy(c->r->content_buffer,  c->r->content_buffer+BUFFER_SIZE/2, BUFFER_SIZE/2);
        bytes_read += (temp = BUFFER_SIZE/2 + read(c->conn_fd, c->r->content_buffer+BUFFER_SIZE/2, BUFFER_SIZE/2));
    }
    write(1, c->r->content_buffer, (int)(boundary_position - c->r->content_buffer));
    write(file_fd, c->r->content_buffer, (int)(boundary_position - c->r->content_buffer));
    close(file_fd);

    // read(c->conn_fd, c->r->content_buffer, BUFFER_SIZE);

    dprintf(c->conn_fd, "%s", FileUploaded);
    return;
}

void handle_quit(client *c){
    if(c->r->route)
        free(c->r->route);
    for(int i=0; i<Number_Of_Header; i++)
        if(c->r->header[i])
            free(c->r->header[i]);
    free(c->r);
    c->r = NULL;
    fprintf(stderr, "client quits\n");
    return;
}

void handle_request(client *c){
    read_method(c);
    read_header(c);

    switch(c->r->method){
        case GET:
        handle_get(c);
        break;
        case POST:
        handle_post(c);
        break;
        default:
        handle_quit(c);
        break;
    }
    return;
}

int main(int argc, char *argv[]){
    init();

    int listenfd, connfd;
    struct sockaddr_in server_addr, client_addr;
    int client_addr_len = sizeof(client_addr);  //
    fd_set readfds;
    int activity;
    int max_sd, sd;
    int maxfd = getdtablesize();    //
    client *clients = (client*)calloc(maxfd, sizeof(client));   //

    // Get socket file descriptor
    if((listenfd = socket(AF_INET , SOCK_STREAM , 0)) < 0){
        ERR_EXIT("socket()");
    }

    if(setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &(int){1}, sizeof(int))<0){
        ERR_EXIT("setsocket()");
    }

    // Set server address information
    bzero(&server_addr, sizeof(server_addr)); // erase the data
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(PORT);

    // Bind the server file descriptor to the server address
    if(bind(listenfd, (struct sockaddr *)&server_addr , sizeof(server_addr)) < 0){
        ERR_EXIT("bind()");
    }

    // Listen on the server file descriptor
    if(listen(listenfd , 3) < 0){
        ERR_EXIT("listen()");
    }
    while(1){

        FD_ZERO(&readfds);
        FD_SET(listenfd , &readfds);
        max_sd = listenfd;

        for (int i = 0; i < maxfd; i++){  
            //socket descriptor 
            sd = clients[i].conn_fd;
                 
            //if valid socket descriptor then add to read list 
            if(clients[i].r != NULL)
                FD_SET(sd , &readfds);  

            //highest file descriptor number, need it for the select function 
            if(sd > max_sd)
                max_sd = sd;
        }  

        if((activity = select(max_sd+1, &readfds, NULL, NULL, NULL) < 0) && (errno!=EINTR)){  
            fprintf(stderr, "select error\n");  
        }
        // Check new connection
        if(FD_ISSET(listenfd, &readfds)){
            connfd = accept(listenfd, (struct sockaddr*)&client_addr, (socklen_t*)&client_addr_len);   //waiting for new connection
            if (connfd < 0) {
                if (errno == EINTR || errno == EAGAIN) continue;  // try again
                if (errno == ENFILE) {
                    (void) fprintf(stderr, "out of file descriptor table ... (maxconn %d)\n", maxfd);
                    continue;
                }
                fprintf(stderr, "accept error\n");  
            }
            clients[connfd].conn_fd = connfd;
            strcpy(clients[connfd].host, inet_ntoa(client_addr.sin_addr));
            fprintf(stderr, "getting a new request... fd %d from %s\n", connfd, clients[connfd].host);
            clients[connfd].r = (request *)malloc(sizeof(request));
        }


        for(int i = 0; i < maxfd; i++){
            if(!FD_ISSET(clients[i].conn_fd, &readfds))
                continue;
            fprintf(stderr, "%d is set\n", i);
            handle_request(&clients[i]);
        }

    }

    close(connfd);
    close(listenfd);
}