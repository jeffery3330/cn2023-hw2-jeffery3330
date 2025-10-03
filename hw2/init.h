#define BUFFER_SIZE 1024

enum method
{
    GET,
    POST,
    QUIT,
    NUMBER_OF_METHOD
};

enum header
{
    Host,
    User_Agent,
    Accept,
    Accept_Language,
    Accept_Encoding,
    Content_Type,
    Content_Length,
    Origin,
    Connection,
    Referer,
    Upgrade_Insecure_Requests,
    Sec_Fetch_Dest,
    Sec_Fetch_Mode,
    Sec_Fetch_Site,
    Sec_Fetch_User,
    Number_Of_Header
};

enum route
{
    _,
    _upload_file,
    _upload_video,
    _file_,
    _file_f,
    _video_,
    _video_v,
    _favicon,
    Number_Of_Route
};

enum tag
{
    FILE_LIST,
    VIDEO_LIST,
    VIDEO_NAME,
    MPD_PATH,
    NUMBER_OF_TAG
};

typedef struct {
    int method;
    char *route;
    char *header[Number_Of_Header];
    char content_buffer[BUFFER_SIZE];
} request;

typedef struct {
    int conn_fd;
    char host[18];  //buffer size in inet_ntoa() is 18
    request *r;
} client;

typedef struct {
    const char **name;
    int size;
} table;

typedef struct e entry;

typedef struct d dir;

struct e{
    dir *d;
    entry *next;
};

struct d{
    char *name;
    char *path;
    entry* h;
};

const char *method_name[] = 
{
    "GET",
    "POST",
    "QUIT"
};

const table method_table = 
{
    method_name,
    NUMBER_OF_METHOD
};

const char *header_name[] = 
{
    "Host",
    "User-Agent",
    "Accept",
    "Accept-Language",
    "Accept-Encoding",
    "Content-Type",
    "Content-Length",
    "Origin",
    "Connection",
    "Referer",
    "Upgrade-Insecure-Requests",
    "Sec-Fetch-Dest",
    "Sec-Fetch-Mode",
    "Sec-Fetch-Site",
    "Sec-Fetch-User"
};

const table header_table = 
{
    header_name,
    Number_Of_Header
};

const char *route_name[] = 
{
    "/",
    "/upload/file",
    "/upload/video",
    "/file/",
    "/file/f",
    "/video/",
    "/video/v",
    "/favicon.ico"
};

const table route_table = 
{
    route_name,
    Number_Of_Route
};

const char *file_name[] = 
{
    "web/index.html",
    "web/uploadf.html",
    "web/uploadv.html",
    "web/listf.rhtml",
    NULL,
    "web/listv.rhtml",
    "web/player.rhtml",
    NULL
};

const table file_table = 
{
    file_name,
    Number_Of_Route
};

const char FileUploaded[] = "HTTP/1.1 200 OK\r\n"
                            "Server: CN2023Server/1.0\r\n"
                            "Content-Type: text/plain\r\n"
                            "Content-Length: 14\r\n"
                            "\r\n"
                            "File Uploaded\n";

const char Unauthorized[] = "HTTP/1.1 401 Unauthorized\r\n"
                            "Server: CN2023Server/1.0\r\n"
                            "WWW-Authenticate: Basic realm=\"B10902040\"\r\n"
                            "Content-Type: text/plain\r\n"
                            "Content-Length: 13\r\n"
                            "\r\n"
                            "Unauthorized\n";

const char NotFound[] = "HTTP/1.1 404 Not Found\r\n"
                        "Server: CN2023Server/1.0\r\n"
                        "Content-Type: text/plain\r\n"
                        "Content-Length: 10\r\n"
                        "\r\n"
                        "Not Found\n";

const char MethodNotAllowed[] = "HTTP/1.1 405 Method Not Allowed\r\n"
                                "Server: CN2023Server/1.0\r\n"
                                "Allow: GET\r\n"
                                "\r\n";

const char *listf[] = 
{
    "<?FILE_LIST?>",
    NULL
};

const char *listv[] = 
{
    "<?VIDEO_LIST?>",
    NULL
};

const char *player[] = 
{
    "<?VIDEO_NAME?>",
    "<?MPD_PATH?>",
    NULL    
};

const char *N[] = 
{
    NULL
};

const char **get_tags_by_route[] = 
{
    N,
    N,
    N,
    listf,
    N,
    listv,
    player,
    N
};

const char *getTagByRoute[] = 
{
    NULL,
    NULL,
    NULL,
    "<?FILE_LIST?>",
    NULL,
    "<?VIDEO_LIST?>",
    "<?VIDEO_NAME?>", "<?MPD_PATH?>"
};

void *memmem(const void *, size_t, const void *, size_t);

entry *new_entry(dir *d){
    entry *e = malloc(sizeof(entry));
    e->d = d;
    e->next = NULL;
    return e;
}

dir *new_dir(char *name, char *path){
    dir *d = malloc(sizeof(dir));
    d->name = malloc(strlen(name));
    d->path = malloc(strlen(path));
    d->h = NULL;
    strcpy(d->name, name);
    strcpy(d->path, path);
    return d;
}

void add_dir(dir *d, char *name, char *path){
    if(strcmp(d->name, "file/") == 0)
        sprintf(path, "web/files/%s", name);
    else if(strcmp(d->name, "video/")==0)
        sprintf(path, "web/videos/%s", name);

    if(d->h == NULL){
        d->h = new_entry(new_dir(name, path));
        return;
    }

    entry *e = d->h;
    while(e->next != NULL)
        e = e->next;
    e->next = new_entry(new_dir(name, path));
    return;
}

void add(dir *root, char *route, char *path){
    char *ptr = route;
    while(*ptr != '\0' && *ptr != '/')
        ptr++;

    if(*ptr == '\0' || *(ptr+1) == '\0'){
        add_dir(root, route, path);
        return;
    }
    entry *e = root->h;
    while(memcmp(e->d->name, route, ptr-route+1) != 0){
        e = e->next;
    }
    add(e->d, ptr+1, path);
}

void walk(dir *root, int depth){
    for(int i=0; i<depth; i++)
        printf("\t");
    printf("%s -> %s\n", root->name, root->path);
    for(entry *e = root->h; e != NULL; e = e->next){
        walk(e->d, depth + 1);
    }
    return;
}

dir *find(dir *root, char *route){
    char *ptr = route;
    while(*ptr != '\0' && *ptr != '/')
        ptr++;

    entry *e = root->h;
    while(memcmp(e->d->name, route, ptr-route+1) != 0){
        e = e->next;
        if(e == NULL)
            return NULL;
    }

    if(*ptr == '\0' || *(ptr+1) == '\0')
        return strcmp(e->d->name, route) == 0? e->d : NULL;

    return find(e->d, ptr+1);
}

dir *root;

int init(){
    /*initialize value for routing*/
    root = new_dir("root", "");
    add(root, "/",              "web/index.html");
    add(root, "/upload/",       "");
    add(root, "/upload/file",   "web/uploadf.html");
    add(root, "/upload/video",  "web/uploadv.html");
    add(root, "/file/",         "web/listf.rhtml");
    add(root, "/video/",        "web/listv.rhtml");
    add(root, "/favicon.ico",   "");
    add(root, "/api/",          "");
    add(root, "/api/file/",     "");
    add(root, "/api/video/",    "");
    // walk(root, 0);
    // char  input[1024];
    // char buffer[1024];
    // while(scanf("%s", input) != EOF){
    //     add(root, input, buffer);
    //     walk(root, 0);
    // }
    return 0;
}

char **split(char *__str, char *__del){
    int __cnt = 0;
    int __last = -2;
    int __strlen = strlen(__str);
    int __dellen = strlen(__del);
    for(int i = 0; i < __strlen; i++){
        int j = 0;
        while(__str[i] != __del[j] && j < __dellen){
            j++;
        }
        if(__str[i] == __del[j]){
            __str[i] = '\0';
            continue;
        }
        if(__last!=i-1){
            __cnt++;
        }
        __last = i;
    }
    __last = -2;
    char **__ret = (char **)malloc(sizeof(char **) * (__cnt+1) );
    for(int i = 0, k = 0; i < __strlen; i++){
        if(__str[i] == '\0'){
            continue;
        }
        if(__last != i-1){
            __ret[k] = __str + i;
            k++;
        }
        __last = i;
    }
    __ret[__cnt] = NULL;
    return __ret;
}