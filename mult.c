#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/time.h>

typedef struct {
    int **A;
    int **B;
    int **C;
    int N;
    int start_row;
    int end_row;
} ThreadData;

void *multiply_rows(void *arg) {
    ThreadData *data = (ThreadData *)arg;

    for (int i = data->start_row; i < data->end_row; i++) {
        for (int j = 0; j < data->N; j++) {
            data->C[i][j] = 0;
            for (int k = 0; k < data->N; k++) {
                data->C[i][j] += data->A[i][k] * data->B[k][j];
            }
        }
    }

    return NULL;
}

int **allocate_matrix(int N) {
    int **matrix = (int **)malloc(N * sizeof(int *));
    if (matrix == NULL) {
        return NULL;
    }

    for (int i = 0; i < N; i++) {
        matrix[i] = (int *)malloc(N * sizeof(int));
        if (matrix[i] == NULL) {
            for (int j = 0; j < i; j++) {
                free(matrix[j]);
            }
            free(matrix);
            return NULL;
        }
    }

    return matrix;
}

void free_matrix(int **matrix, int N) {
    if (matrix == NULL) {
        return;
    }

    for (int i = 0; i < N; i++) {
        free(matrix[i]);
    }
    free(matrix);
}

int read_matrix(const char *filename, int **matrix, int N) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        return 0;
    }

    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            if (fscanf(fp, "%d", &matrix[i][j]) != 1) {
                fclose(fp);
                return 0;
            }
        }
    }

    fclose(fp);
    return 1;
}

int write_matrix(const char *filename, int **matrix, int N) {
    FILE *fp = fopen(filename, "w");
    if (fp == NULL) {
        return 0;
    }

    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            fprintf(fp, "%d\n", matrix[i][j]);
        }
    }

    fclose(fp);
    return 1;
}

int main(int argc, char *argv[]) {
    if (argc != 6) {
        fprintf(stderr, "Usage: %s <numThreads> <N> <filename for A> <filename for B> <filename for C>\n", argv[0]);
        return 1;
    }

    int numThreads = atoi(argv[1]);
    int N = atoi(argv[2]);

    if (numThreads < 1 || numThreads > 8 || N <= 0) {
        fprintf(stderr, "Error: numThreads must be between 1 and 8, and N must be positive.\n");
        return 1;
    }

    int **A = allocate_matrix(N);
    int **B = allocate_matrix(N);
    int **C = allocate_matrix(N);

    if (A == NULL || B == NULL || C == NULL) {
        fprintf(stderr, "Error: memory allocation failed.\n");
        free_matrix(A, N);
        free_matrix(B, N);
        free_matrix(C, N);
        return 1;
    }

    if (!read_matrix(argv[3], A, N)) {
        fprintf(stderr, "Error: failed to read matrix A from %s\n", argv[3]);
        free_matrix(A, N);
        free_matrix(B, N);
        free_matrix(C, N);
        return 1;
    }

    if (!read_matrix(argv[4], B, N)) {
        fprintf(stderr, "Error: failed to read matrix B from %s\n", argv[4]);
        free_matrix(A, N);
        free_matrix(B, N);
        free_matrix(C, N);
        return 1;
    }

    pthread_t *threads = (pthread_t *)malloc(numThreads * sizeof(pthread_t));
    ThreadData *threadData = (ThreadData *)malloc(numThreads * sizeof(ThreadData));

    if (threads == NULL || threadData == NULL) {
        fprintf(stderr, "Error: thread allocation failed.\n");
        free(threads);
        free(threadData);
        free_matrix(A, N);
        free_matrix(B, N);
        free_matrix(C, N);
        return 1;
    }

    struct timeval start, end;
    gettimeofday(&start, NULL);

    int rows_per_thread = N / numThreads;
    int extra_rows = N % numThreads;
    int current_row = 0;

    for (int i = 0; i < numThreads; i++) {
        int rows_for_this_thread = rows_per_thread;
        if (i < extra_rows) {
            rows_for_this_thread++;
        }

        threadData[i].A = A;
        threadData[i].B = B;
        threadData[i].C = C;
        threadData[i].N = N;
        threadData[i].start_row = current_row;
        threadData[i].end_row = current_row + rows_for_this_thread;

        if (pthread_create(&threads[i], NULL, multiply_rows, &threadData[i]) != 0) {
            fprintf(stderr, "Error: failed to create thread %d\n", i);
            for (int j = 0; j < i; j++) {
                pthread_join(threads[j], NULL);
            }
            free(threads);
            free(threadData);
            free_matrix(A, N);
            free_matrix(B, N);
            free_matrix(C, N);
            return 1;
        }

        current_row = threadData[i].end_row;
    }

    for (int i = 0; i < numThreads; i++) {
        pthread_join(threads[i], NULL);
    }

    gettimeofday(&end, NULL);

    long seconds = end.tv_sec - start.tv_sec;
    long microseconds = end.tv_usec - start.tv_usec;
    double elapsed = seconds + microseconds / 1000000.0;

    printf("Total execution time: %.6f seconds\n", elapsed);

    if (!write_matrix(argv[5], C, N)) {
        fprintf(stderr, "Error: failed to write matrix C to %s\n", argv[5]);
        free(threads);
        free(threadData);
        free_matrix(A, N);
        free_matrix(B, N);
        free_matrix(C, N);
        return 1;
    }

    free(threads);
    free(threadData);
    free_matrix(A, N);
    free_matrix(B, N);
    free_matrix(C, N);

    return 0;
}
