/*
 * File Management System using POSIX System Calls
 *
 * Features:
 * - Add record
 * - View all records
 * - Search record by ID
 * - Update record by ID
 * - Delete record by ID (soft delete)
 * - Count active records
 *
 * System calls used:
 * - open()
 * - read()
 * - write()
 * - lseek()
 * - close()
 *
 * Compile:
 *   gcc -Wall -Wextra -pedantic -std=c11 file_mgmt_v3.c -o file_mgmt_v3
 *
 * Run:
 *   ./file_mgmt_v3
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>

#define DATA_FILE "records.dat"
#define NAME_LEN 50

typedef struct {
    int id;
    char name[NAME_LEN];
    float salary;
    int is_deleted;   // 0 = active, 1 = deleted
} Record;

static void clear_input_buffer(void);
static void read_string(const char *prompt, char *buffer, size_t size);
static int open_file_rw(const char *filename);
static int find_record_by_id(int fd, int target_id, Record *out_record, off_t *out_offset);
static void add_record(void);
static void view_records(void);
static void search_record(void);
static void update_record(void);
static void delete_record(void);
static void count_records(void);
static void print_record(const Record *rec);

static void clear_input_buffer(void) {
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {
        /* discard extra input */
    }
}

static void read_string(const char *prompt, char *buffer, size_t size) {
    printf("%s", prompt);
    if (fgets(buffer, (int)size, stdin) == NULL) {
        fprintf(stderr, "Input error.\n");
        exit(EXIT_FAILURE);
    }

    buffer[strcspn(buffer, "\n")] = '\0';
}

static int open_file_rw(const char *filename) {
    int fd = open(filename, O_RDWR | O_CREAT, 0644);
    if (fd == -1) {
        perror("open");
    }
    return fd;
}

static int find_record_by_id(int fd, int target_id, Record *out_record, off_t *out_offset) {
    Record rec;
    ssize_t bytes_read;
    off_t current_offset;

    if (lseek(fd, 0, SEEK_SET) == (off_t)-1) {
        perror("lseek");
        return -1;
    }

    while ((bytes_read = read(fd, &rec, sizeof(Record))) == (ssize_t)sizeof(Record)) {
        current_offset = lseek(fd, 0, SEEK_CUR);
        if (current_offset == (off_t)-1) {
            perror("lseek");
            return -1;
        }

        if (rec.id == target_id && rec.is_deleted == 0) {
            if (out_record != NULL) {
                *out_record = rec;
            }
            if (out_offset != NULL) {
                *out_offset = current_offset - (off_t)sizeof(Record);
            }
            return 1;
        }
    }

    if (bytes_read == -1) {
        perror("read");
        return -1;
    }

    return 0;
}

static void print_record(const Record *rec) {
    printf("ID      : %d\n", rec->id);
    printf("Name    : %s\n", rec->name);
    printf("Salary  : %.2f\n", rec->salary);
    printf("-----------------------------\n");
}

static void add_record(void) {
    int fd;
    Record rec;
    Record temp;
    off_t offset;
    ssize_t bytes_written;

    fd = open_file_rw(DATA_FILE);
    if (fd == -1) {
        return;
    }

    printf("\nEnter ID: ");
    if (scanf("%d", &rec.id) != 1) {
        fprintf(stderr, "Invalid ID input.\n");
        clear_input_buffer();
        close(fd);
        return;
    }
    clear_input_buffer();

    if (find_record_by_id(fd, rec.id, &temp, &offset) == 1) {
        printf("Record with ID %d already exists.\n", rec.id);
        close(fd);
        return;
    }

    read_string("Enter Name: ", rec.name, sizeof(rec.name));

    printf("Enter Salary: ");
    if (scanf("%f", &rec.salary) != 1) {
        fprintf(stderr, "Invalid salary input.\n");
        clear_input_buffer();
        close(fd);
        return;
    }
    clear_input_buffer();

    rec.is_deleted = 0;

    if (lseek(fd, 0, SEEK_END) == (off_t)-1) {
        perror("lseek");
        close(fd);
        return;
    }

    bytes_written = write(fd, &rec, sizeof(Record));
    if (bytes_written != (ssize_t)sizeof(Record)) {
        perror("write");
        close(fd);
        return;
    }

    printf("Record added successfully.\n");
    close(fd);
}

static void view_records(void) {
    int fd;
    Record rec;
    ssize_t bytes_read;
    int found = 0;

    fd = open(DATA_FILE, O_RDONLY);
    if (fd == -1) {
        if (errno == ENOENT) {
            printf("No records file found.\n");
        } else {
            perror("open");
        }
        return;
    }

    printf("\n--- Active Records ---\n");
    while ((bytes_read = read(fd, &rec, sizeof(Record))) == (ssize_t)sizeof(Record)) {
        if (rec.is_deleted == 0) {
            print_record(&rec);
            found = 1;
        }
    }

    if (bytes_read == -1) {
        perror("read");
        close(fd);
        return;
    }

    if (!found) {
        printf("No active records found.\n");
    }

    close(fd);
}

static void search_record(void) {
    int fd;
    int id;
    Record rec;
    off_t offset;
    int result;

    fd = open(DATA_FILE, O_RDONLY);
    if (fd == -1) {
        if (errno == ENOENT) {
            printf("No records file found.\n");
        } else {
            perror("open");
        }
        return;
    }

    printf("\nEnter ID to search: ");
    if (scanf("%d", &id) != 1) {
        fprintf(stderr, "Invalid ID input.\n");
        clear_input_buffer();
        close(fd);
        return;
    }
    clear_input_buffer();

    result = find_record_by_id(fd, id, &rec, &offset);
    if (result == 1) {
        printf("Record found:\n");
        print_record(&rec);
    } else if (result == 0) {
        printf("Record with ID %d not found.\n", id);
    }

    close(fd);
}

static void update_record(void) {
    int fd;
    int id;
    Record rec;
    off_t offset;
    int result;
    ssize_t bytes_written;

    fd = open_file_rw(DATA_FILE);
    if (fd == -1) {
        return;
    }

    printf("\nEnter ID to update: ");
    if (scanf("%d", &id) != 1) {
        fprintf(stderr, "Invalid ID input.\n");
        clear_input_buffer();
        close(fd);
        return;
    }
    clear_input_buffer();

    result = find_record_by_id(fd, id, &rec, &offset);
    if (result == 0) {
        printf("Record with ID %d not found.\n", id);
        close(fd);
        return;
    } else if (result == -1) {
        close(fd);
        return;
    }

    printf("Current record details:\n");
    print_record(&rec);

    read_string("Enter New Name: ", rec.name, sizeof(rec.name));

    printf("Enter New Salary: ");
    if (scanf("%f", &rec.salary) != 1) {
        fprintf(stderr, "Invalid salary input.\n");
        clear_input_buffer();
        close(fd);
        return;
    }
    clear_input_buffer();

    if (lseek(fd, offset, SEEK_SET) == (off_t)-1) {
        perror("lseek");
        close(fd);
        return;
    }

    bytes_written = write(fd, &rec, sizeof(Record));
    if (bytes_written != (ssize_t)sizeof(Record)) {
        perror("write");
        close(fd);
        return;
    }

    printf("Record updated successfully.\n");
    close(fd);
}

static void delete_record(void) {
    int fd;
    int id;
    Record rec;
    off_t offset;
    int result;
    ssize_t bytes_written;

    fd = open_file_rw(DATA_FILE);
    if (fd == -1) {
        return;
    }

    printf("\nEnter ID to delete: ");
    if (scanf("%d", &id) != 1) {
        fprintf(stderr, "Invalid ID input.\n");
        clear_input_buffer();
        close(fd);
        return;
    }
    clear_input_buffer();

    result = find_record_by_id(fd, id, &rec, &offset);
    if (result == 0) {
        printf("Record with ID %d not found.\n", id);
        close(fd);
        return;
    } else if (result == -1) {
        close(fd);
        return;
    }

    rec.is_deleted = 1;

    if (lseek(fd, offset, SEEK_SET) == (off_t)-1) {
        perror("lseek");
        close(fd);
        return;
    }

    bytes_written = write(fd, &rec, sizeof(Record));
    if (bytes_written != (ssize_t)sizeof(Record)) {
        perror("write");
        close(fd);
        return;
    }

    printf("Record deleted successfully (soft delete).\n");
    close(fd);
}

static void count_records(void) {
    int fd;
    Record rec;
    ssize_t bytes_read;
    int count = 0;

    fd = open(DATA_FILE, O_RDONLY);
    if (fd == -1) {
        if (errno == ENOENT) {
            printf("No records file found.\n");
        } else {
            perror("open");
        }
        return;
    }

    while ((bytes_read = read(fd, &rec, sizeof(Record))) == (ssize_t)sizeof(Record)) {
        if (rec.is_deleted == 0) {
            count++;
        }
    }

    if (bytes_read == -1) {
        perror("read");
        close(fd);
        return;
    }

    printf("Total active records: %d\n", count);
    close(fd);
}

int main(void) {
    int choice;

    while (1) {
        printf("\n========== File Management System ==========\n");
        printf("1. Add Record\n");
        printf("2. View All Records\n");
        printf("3. Search Record by ID\n");
        printf("4. Update Record by ID\n");
        printf("5. Delete Record by ID\n");
        printf("6. Count Active Records\n");
        printf("7. Exit\n");
        printf("Enter your choice: ");

        if (scanf("%d", &choice) != 1) {
            fprintf(stderr, "Invalid menu choice.\n");
            clear_input_buffer();
            continue;
        }
        clear_input_buffer();

        switch (choice) {
            case 1:
                add_record();
                break;
            case 2:
                view_records();
                break;
            case 3:
                search_record();
                break;
            case 4:
                update_record();
                break;
            case 5:
                delete_record();
                break;
            case 6:
                count_records();
                break;
            case 7:
                printf("Exiting program.\n");
                return 0;
            default:
                printf("Invalid choice. Please try again.\n");
        }
    }

    return 0;
}