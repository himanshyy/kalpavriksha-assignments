#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TABLE_SIZE 2003
#define DATA_SIZE 100
#define MAX_CAPACITY 1000

struct node
{
    int key;
    char data[DATA_SIZE];
    struct node *prev;
    struct node *next;
};

struct hashEntry
{
    struct node *node;
    struct hashEntry *next;
};

int hashFunction(int key);
int insertHash(int key, struct node *newnode);
struct node *findNode(int key);
void addToHead(struct node *newnode);
void deleteNode(struct node *target);
void moveToHead(struct node *target);
void removeHash(int key);
void createCache(int newCapacity);
void put(int key, char data[]);
char *get(int key);
void freeCache();

struct LRUCache
{
    struct hashEntry *hashMap[TABLE_SIZE];

    struct node *head;
    struct node *tail;

    int capacityCount;
    int capacity;
    int cacheCreated;
};

struct LRUCache cache = {0};

int main()
{
    char command[20];
    char data[DATA_SIZE];
    int key;
    int newCapacity;

    printf("\n");
    printf("========================================\n");
    printf("          LRU CACHE PROGRAM             \n");
    printf("========================================\n");

    printf("\nAvailable Commands:\n\n");

    printf("1. createCache <capacity>\n");
    printf("   Creates a cache with given capacity.\n\n");

    printf("2. put <key> <data>\n");
    printf("   Inserts a new key-data pair into cache.\n");
    printf("   Updates data if key already exists.\n\n");

    printf("3. get <key>\n");
    printf("   Retrieves data for the given key.\n\n");

    printf("4. exit\n");
    printf("   Exits the program.\n");

    printf("\n========================================\n");
    printf("Enter your commands below:\n\n");

    while (1)
    {
        if (scanf("%19s", command) != 1)
        {
            break;
        }

        if (strcmp(command, "createCache") == 0)
        {
            if (scanf("%d", &newCapacity) != 1)
            {
                break;
            }
            createCache(newCapacity);
        }
        else if (strcmp(command, "put") == 0)
        {
            if (scanf("%d", &key) != 1)
            {
                break;
            }

            if (scanf("%99s", data) != 1)
            {
                break;
            }

            put(key, data);
        }
        else if (strcmp(command, "get") == 0)
        {
            if (scanf("%d", &key) != 1)
            {
                break;
            }

            char *result = get(key);

            if (result != NULL)
            {
                printf("%s\n", result);
            }
            else
            {
                printf("NULL\n");
            }
        }
        else if (strcmp(command, "exit") == 0)
        {
            break;
        }
    }

    freeCache();
    return 0;
}

int hashFunction(int key)
{
    int index = ((key % TABLE_SIZE) + TABLE_SIZE) % TABLE_SIZE;
    return index;
}

int insertHash(int key, struct node *newnode)
{
    int index = hashFunction(key);
    struct hashEntry *newEntry;
    newEntry = malloc(sizeof(struct hashEntry));
    if (newEntry == NULL)
    {
        return 0;
    }

    newEntry->node = newnode;
    newEntry->next = cache.hashMap[index];
    cache.hashMap[index] = newEntry;
    return 1;
}

struct node *findNode(int key)
{
    int index = hashFunction(key);
    struct hashEntry *temp = cache.hashMap[index];
    while (temp != NULL)
    {
        if (temp->node->key == key)
        {
            return temp->node;
        }
        temp = temp->next;
    }
    return NULL;
}

void addToHead(struct node *newnode)
{
    if (cache.head == NULL)
    {
        newnode->prev = NULL;
        newnode->next = NULL;
        cache.head = newnode;
        cache.tail = newnode;
    }
    else
    {
        cache.head->prev = newnode;
        newnode->prev = NULL;
        newnode->next = cache.head;
        cache.head = newnode;
    }
}

void deleteNode(struct node *target)
{
    if (target->prev == NULL)
    {
        cache.head = target->next;
    }
    else
    {
        target->prev->next = target->next;
    }

    if (target->next == NULL)
    {
        cache.tail = target->prev;
    }
    else
    {
        target->next->prev = target->prev;
    }
    target->next = NULL;
    target->prev = NULL;
}

void moveToHead(struct node *target)
{
    if (cache.head == target)
    {
        return;
    }
    deleteNode(target);
    addToHead(target);
}

void removeHash(int key)
{
    int index = hashFunction(key);
    struct hashEntry *temp = cache.hashMap[index];
    struct hashEntry *prev = NULL;

    while (temp != NULL)
    {
        if (temp->node->key == key)
        {
            if (prev == NULL)
            {
                cache.hashMap[index] = temp->next;
            }
            else
            {
                prev->next = temp->next;
            }
            free(temp);
            return;
        }
        prev = temp;
        temp = temp->next;
    }
}

void createCache(int newCapacity)
{
    if (cache.cacheCreated)
    {
        printf("Cache already created\n");
        return;
    }

    if (newCapacity <= 0 || newCapacity > MAX_CAPACITY)
    {
        printf("Invalid Capacity! Capacity must be between 1 and 1000.\n");
        return;
    }

    cache.capacity = newCapacity;
    cache.cacheCreated = 1;
    printf("Cache created successfully! Capacity: %d\n", cache.capacity);
}

void put(int key, char data[])
{
    if (!cache.cacheCreated)
    {
        printf("Please create cache first\n");
        return;
    }

    struct node *existing = findNode(key);

    if (existing != NULL)
    {
        strcpy(existing->data, data);
        moveToHead(existing);
    }
    else
    {
        struct node *newnode = malloc(sizeof(struct node));

        if (newnode == NULL)
        {
            printf("Memory allocation failed\n");
            return;
        }

        newnode->key = key;
        strcpy(newnode->data, data);

        newnode->prev = NULL;
        newnode->next = NULL;

        if (!insertHash(key, newnode))
        {
            free(newnode);
            printf("Memory allocation failed\n");
            return;
        }

        if (cache.capacityCount >= cache.capacity)
        {
            struct node *oldTail = cache.tail;
            int oldKey = oldTail->key;

            deleteNode(oldTail);
            removeHash(oldKey);

            free(oldTail);
            cache.capacityCount--;
        }

        addToHead(newnode);
        cache.capacityCount++;
    }
}

char *get(int key)
{
    if (!cache.cacheCreated)
    {
        return NULL;
    }

    struct node *result = findNode(key);

    if (result != NULL)
    {
        moveToHead(result);
        return result->data;
    }

    return NULL;
}

void freeCache()
{
    struct node *temp = cache.head;

    while (temp != NULL)
    {
        struct node *nextNode = temp->next;
        free(temp);
        temp = nextNode;
    }

    for (int i = 0; i < TABLE_SIZE; i++)
    {
        struct hashEntry *entry = cache.hashMap[i];

        while (entry != NULL)
        {
            struct hashEntry *nextEntry = entry->next;
            free(entry);
            entry = nextEntry;
        }

        cache.hashMap[i] = NULL;
    }

    cache.head = NULL;
    cache.tail = NULL;
    cache.capacityCount = 0;
    cache.capacity = 0;
    cache.cacheCreated = 0;
}