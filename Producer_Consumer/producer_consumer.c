#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#define MAX_ELEMENTS 100000
#define MAX_THREADS 10
#define MAX_BUFFER_SIZE 1000

struct Buffer
{
    int *items;
    int capacity;
    int front;
    int rear;
    int count;

    pthread_mutex_t mutex;
    pthread_cond_t notFull;
    pthread_cond_t notEmpty;
};

struct ProducerData
{
    int *inputItems;
    int startIndex;
    int endIndex;
};

struct Buffer sharedBuffer;

int numberOfElements;
int totalConsumed = 0;
long long totalSum = 0;
int stopFlag = 0;

int initializeBuffer(int capacity)
{
    sharedBuffer.items = malloc(capacity * sizeof(int));

    if (sharedBuffer.items == NULL)
    {
        printf("Memory allocation failed.\n");
        return 0;
    }

    sharedBuffer.capacity = capacity;
    sharedBuffer.front = 0;
    sharedBuffer.rear = 0;
    sharedBuffer.count = 0;

    if (pthread_mutex_init(&sharedBuffer.mutex, NULL) != 0)
    {
        free(sharedBuffer.items);
        sharedBuffer.items = NULL;
        return 0;
    }

    if (pthread_cond_init(&sharedBuffer.notFull, NULL) != 0)
    {
        pthread_mutex_destroy(&sharedBuffer.mutex);
        free(sharedBuffer.items);
        sharedBuffer.items = NULL;
        return 0;
    }

    if (pthread_cond_init(&sharedBuffer.notEmpty, NULL) != 0)
    {
        pthread_cond_destroy(&sharedBuffer.notFull);
        pthread_mutex_destroy(&sharedBuffer.mutex);
        free(sharedBuffer.items);
        sharedBuffer.items = NULL;
        return 0;
    }

    return 1;
}

int insert(int value)
{
    pthread_mutex_lock(&sharedBuffer.mutex);

    while (sharedBuffer.count == sharedBuffer.capacity && !stopFlag)
    {
        pthread_cond_wait(&sharedBuffer.notFull, &sharedBuffer.mutex);
    }

    if (stopFlag)
    {
        pthread_mutex_unlock(&sharedBuffer.mutex);
        return 0;
    }

    sharedBuffer.items[sharedBuffer.rear] = value;

    sharedBuffer.rear = (sharedBuffer.rear + 1) % sharedBuffer.capacity;

    sharedBuffer.count++;

    pthread_cond_signal(&sharedBuffer.notEmpty);

    pthread_mutex_unlock(&sharedBuffer.mutex);

    return 1;
}

void *produce(void *arg)
{
    struct ProducerData *data = (struct ProducerData *)arg;

    for (int i = data->startIndex; i < data->endIndex; i++)
    {
        if (insert(data->inputItems[i]) == 0)
        {
            break;
        }
    }

    return NULL;
}

int removeElement(int *value)
{
    pthread_mutex_lock(&sharedBuffer.mutex);

    while (sharedBuffer.count == 0 && totalConsumed < numberOfElements && !stopFlag)
    {
        pthread_cond_wait(&sharedBuffer.notEmpty, &sharedBuffer.mutex);
    }

    if (stopFlag || totalConsumed == numberOfElements)
    {
        pthread_mutex_unlock(&sharedBuffer.mutex);
        return 0;
    }

    *value = sharedBuffer.items[sharedBuffer.front];

    sharedBuffer.front = (sharedBuffer.front + 1) % sharedBuffer.capacity;

    sharedBuffer.count--;

    totalConsumed++;
    totalSum += *value;

    pthread_cond_signal(&sharedBuffer.notFull);

    if (totalConsumed == numberOfElements)
    {
        pthread_cond_broadcast(&sharedBuffer.notEmpty);
    }

    pthread_mutex_unlock(&sharedBuffer.mutex);

    return 1;
}

void stopAll()
{
    pthread_mutex_lock(&sharedBuffer.mutex);

    stopFlag = 1;

    pthread_cond_broadcast(&sharedBuffer.notFull);
    pthread_cond_broadcast(&sharedBuffer.notEmpty);

    pthread_mutex_unlock(&sharedBuffer.mutex);
}

void *consume(void *arg)
{
    (void)arg;

    int value;

    while (1)
    {
        int result = removeElement(&value);

        if (result == 0)
        {
            break;
        }
    }

    return NULL;
}

void destroyBuffer()
{
    pthread_mutex_destroy(&sharedBuffer.mutex);

    pthread_cond_destroy(&sharedBuffer.notFull);
    pthread_cond_destroy(&sharedBuffer.notEmpty);

    free(sharedBuffer.items);
}

int main()
{
    int numberOfProducers;
    int numberOfConsumers;
    int bufferSize;

    if (scanf("%d %d %d %d", &numberOfElements, &numberOfProducers, &numberOfConsumers, &bufferSize) != 4)
    {
        printf("Invalid input.\n");
        return 1;
    }

    if (numberOfElements < 1 || numberOfElements > MAX_ELEMENTS || numberOfProducers < 1 || numberOfProducers > MAX_THREADS || numberOfConsumers < 1 || numberOfConsumers > MAX_THREADS || bufferSize < 1 || bufferSize > MAX_BUFFER_SIZE)
    {
        printf("Invalid input values.\n");
        return 1;
    }

    int *inputItems = malloc(numberOfElements * sizeof(int));

    if (inputItems == NULL)
    {
        printf("Memory allocation failed.\n");
        return 1;
    }

    for (int i = 0; i < numberOfElements; i++)
    {
        if (scanf("%d", &inputItems[i]) != 1 || inputItems[i] <= 0)
        {
            printf("Invalid element. Enter positive integers only.\n");
            free(inputItems);
            return 1;
        }
    }

    if (initializeBuffer(bufferSize) == 0)
    {
        printf("Buffer initialization failed.\n");
        free(inputItems);
        return 1;
    }

    pthread_t producerThreads[MAX_THREADS];
    pthread_t consumerThreads[MAX_THREADS];

    struct ProducerData producerData[MAX_THREADS];

    int startedProducers = 0;
    int startedConsumers = 0;
    int failed = 0;

    for (int i = 0; i < numberOfConsumers; i++)
    {
        if (pthread_create(&consumerThreads[i], NULL, consume, NULL) != 0)
        {
            failed = 1;
            stopAll();
            break;
        }

        startedConsumers++;
    }

    int startIndex = 0;

    int baseElements = numberOfElements / numberOfProducers;

    int remainingElements = numberOfElements % numberOfProducers;

    for (int i = 0; !failed && i < numberOfProducers; i++)
    {
        int assignedElements = baseElements;

        if (i < remainingElements)
        {
            assignedElements++;
        }

        producerData[i].inputItems = inputItems;
        producerData[i].startIndex = startIndex;
        producerData[i].endIndex = startIndex + assignedElements;

        startIndex = producerData[i].endIndex;

        if (pthread_create(&producerThreads[i], NULL, produce, &producerData[i]) != 0)
        {
            failed = 1;
            stopAll();
            break;
        }

        startedProducers++;
    }

    for (int i = 0; i < startedProducers; i++)
    {
        pthread_join(producerThreads[i], NULL);
    }

    for (int i = 0; i < startedConsumers; i++)
    {
        pthread_join(consumerThreads[i], NULL);
    }

    if (failed)
    {
        printf("Thread creation failed.\n");

        destroyBuffer();
        free(inputItems);

        return 1;
    }

    printf("Total elements consumed: %d\n", totalConsumed);
    printf("Sum of elements: %lld\n", totalSum);

    destroyBuffer();
    free(inputItems);

    return 0;
}
