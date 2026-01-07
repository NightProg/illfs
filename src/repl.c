#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <illfs/illfs.h>

#define MAX_INPUT 1024

int main() {
    char input[MAX_INPUT];

    IllFS *fs = NULL;
    int fd = -1;

    printf("******************************************\n");
    printf("*        Welcome to the IllFS REPL       *\n");
    printf("******************************************\n");
    while (1) {
        printf("> ");           // prompt
        if (!fgets(input, MAX_INPUT, stdin)) break;
        input[strcspn(input, "\n")] = 0;
        if (strcmp(input, "exit") == 0) {
            break;
        }
        char* command = strtok(input, " ");
        if (strcmp(command, "mkfs") == 0) {
            char* drive = strtok(NULL, " ");
            if (!drive) {
                printf("Usage: mkfs <drive>\n");
                continue;
            }

            printf("Are you sure you want to format %s to IllFS ? This will erase all data. (yes/no): ", drive);
            char confirmation[10];
            if (!fgets(confirmation, sizeof(confirmation), stdin)) continue;
            confirmation[strcspn(confirmation, "\n")] = 0;
            if (strcmp(confirmation, "yes") == 0) {
                fd = open(drive, O_RDWR);
                if (fd < 0) {
                    printf("Error opening drive %s.\n", drive);
                    continue;
                }
                fs = illfs_mkfs(fd);
                if (!fs) {
                    printf("Error creating IllFS filesystem on %s.\n", drive);
                    close(fd);
                    continue;
                }
                printf("Filesystem created successfully on %s.\n", drive);
            } else {
                printf("Operation cancelled.\n");
            }
        } else if (strcmp(command, "read") == 0) {
            char* path = strtok(NULL, " ");
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
                continue;
            }
            if (!path) {
                printf("Usage: read <file_path>\n");
                continue;
            }
            uint64_t size = illfs_size_of_file(fs, path);
            if (size == (uint64_t)-1) {
                printf("Error reading file %s.\n", path);
                continue;
            }
            char* buffer = malloc(size + 1);
            illfs_read_file(fs, path, buffer, size);
            buffer[size] = '\0';
            printf("Content of %s:\n%s\n", path, buffer);
            free(buffer);
        } else if (strcmp(command, "write") == 0) {
            char* path = strtok(NULL, " ");
            char* content = strtok(NULL, "");
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
            }
            if (!path || !content) {
                printf("Usage: write <file_path> <content>\n");
                continue;
            }
            illfs_write_file(fs, path, content, strlen(content));
            printf("Wrote to %s successfully.\n", path);
        } else if (strcmp(command, "ls") == 0) {
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
                continue;
            }
            char* path = strtok(NULL, " ");
            if (!path) {
                path = "/";
            }
            illfs_list_directory(fs, path);
        } else if (strcmp(command, "open") == 0) {
            char* drive = strtok(NULL, " ");
            if (!drive) {
                printf("Usage: open <drive>\n");
                continue;
            }
            fd = open(drive, O_RDWR);
            if (fd < 0) {
                printf("Error opening drive %s.\n", drive);
                continue;
            }
            fs = illfs_open(fd);
            if (!fs) {
                printf("Error opening IllFS filesystem on %s.\n", drive);
                close(fd);
                continue;
            }
            printf("Filesystem opened successfully on %s.\n", drive);
        } else if (strcmp(command, "create") == 0) {
            char* subcommand = strtok(NULL, " ");
            char* path = strtok(NULL, " ");
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
                continue;
            }
            if (!subcommand || !path) {
                printf("Usage: create <file|dir> <path>\n");
                continue;
            }
            if (strcmp(subcommand, "file") == 0) {
                if (illfs_create_file(fs, path) == UINT64_MAX) {
                    printf("Error creating file %s.\n", path);
                } else {
                    printf("File %s created successfully.\n", path);
                }
            } else if (strcmp(subcommand, "dir") == 0) {
                if (illfs_create_dir(fs, path) == UINT64_MAX) {
                    printf("Error creating directory %s.\n", path);
                } else {
                    printf("Directory %s created successfully.\n", path);
                }
            } else {
                printf("Unknown subcommand for create: %s\n", subcommand);
            }

        } else if (strcmp(command, "sync") == 0) {
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
                continue;
            }
            illfs_sync(fs);
            printf("Filesystem synchronized successfully.\n");
        } else if (strcmp(command, "size-of") == 0) {
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
                continue;
            }
            char* path = strtok(NULL, " ");
            if (!path) {
                printf("Usage: size-of <file_path>\n");
                continue;
            }
            uint64_t size = illfs_size_of_file(fs, path);
            if (size == (uint64_t)-1) {
                printf("Error getting size of file %s.\n", path);
            } else {
                printf("Size of %s: %lu bytes\n", path, size);
            }

        } else if (strcmp(command, "delfile") == 0) {
            char* path = strtok(NULL, " ");
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
                continue;
            }
            if (!path) {
                printf("Usage: delfile <file_path>\n");
                continue;
            }
            if (illfs_delete_file(fs, path) != 0) {
                printf("Error deleting file %s.\n", path);
            } else {
                printf("File %s deleted successfully.\n", path);
            }

        } else if (strcmp(command, "deldir") == 0) {
            char* path = strtok(NULL, " ");
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
                continue;
            }
            if (!path) {
                printf("Usage: deldir <directory_path>\n");
                continue;
            }
            if (illfs_delete_dir(fs, path) != 0) {
                printf("Error deleting directory %s.\n", path);
            } else {
                printf("Directory %s deleted successfully.\n", path);
            }
        } else if (strcmp(command, "copy") == 0) {
            if (!fs) {
                printf("No filesystem is mounted. Use mkfs to create one or use open to open one.\n");
                continue;
            }
            char* src_path = strtok(NULL, " ");
            char* dest_path = strtok(NULL, " ");
            if (!src_path || !dest_path) {
                printf("Usage: copy <src_path> <dest_path>\n");
                continue;
            }
            if (illfs_copy(fs, src_path, dest_path) != 0) {
                printf("Error copying from %s to %s.\n", src_path, dest_path);
            } else {
                printf("Copied from %s to %s successfully.\n", src_path, dest_path);
            }

        } else if (strcmp(command, "help") == 0) {
            printf("Available commands:\n");
            printf("  mkfs <drive>          - Create a new IllFS filesystem on the specified drive\n");
            printf("  open <drive>         - Open an existing IllFS filesystem on the specified drive\n");
            printf("  read <file_path>     - Read and display the content of a file\n");
            printf("  write <file_path> <content> - Write content to a file\n");
            printf("  ls [directory_path]  - List contents of a directory (default is root)\n");
            printf("  create <file|dir> <path> - Create a new file or directory at the specified path\n");
            printf("  size-of <file_path>  - Get the size of a file\n");
            printf("  sync                 - Synchronize the filesystem to disk\n");
            printf("  delfile <file_path>   - Delete a file at the specified path\n");
            printf("  help                 - Show this help message\n");
            printf("  copy <src_path> <dest_path> - Copy a file or directory from src_path to dest_path\n");
            printf("  exit                 - Exit the CLI\n");
        } else {
            printf("Unknown command: %s\n", command);
        }
    }

    if (fs) {
        illfs_sync(fs);
        illfs_close(fs);
    }

    return 0;
}

/*
    int fd = open("/dev/loop0", O_RDWR);
if (fd < 0) {
fprintf(stderr, "Error opening /dev/loop0\n");
}

IllFS *fs = illfs_mkfs(fd);
if (!fs) {
fprintf(stderr, "Error creating filesystem\n");
close(fd);
return 1;
}

illfs_create_dir(fs, "/docs");
illfs_create_dir(fs, "/docs/opoo");
illfs_create_file(fs, "/docs/opoo/hello.txt");
illfs_create_file(fs, "/docs/opoo/world.txt");
illfs_write_file(fs, "/docs/opoo/hello.txt", "Hello, IllFS!", 13);
illfs_write_file(fs, "/docs/opoo/world.txt", "Welcome to IllFS.", 18);
illfs_sync(fs);
illfs_list_directory(fs, "/docs");
illfs_list_directory(fs, "/docs/opoo");
char buffer[50] = {0};
illfs_read_file(fs, "/docs/opoo/hello.txt", buffer, 13);
printf("Read from hello.txt: %s\n", buffer);
illfs_read_file(fs, "/docs/opoo/world.txt", buffer, 18);
printf("Read from world.txt: %s\n", buffer);

illfs_sync(fs);
illfs_close(fs);
*/