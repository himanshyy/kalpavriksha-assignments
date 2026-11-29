#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TABLE_SIZE 2003

struct node
{
    int key;
    char data[100];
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
void get(int key);
void freeCache();

struct hashEntry *hashMap[TABLE_SIZE] = {NULL};
struct node *head = NULL;
struct node *tail = NULL;
int capacityCount = 0;
int capacity = 0;
int cacheCreated = 0;

int main()
{
    char command[20];
    char data[100];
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
            scanf("%d", &key);
            scanf("%99s", data);

            put(key, data);
        }
        else if (strcmp(command, "get") == 0)
        {
            scanf("%d", &key);
            get(key);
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
    newEntry->next = hashMap[index];
    hashMap[index] = newEntry;
    return 1;
}

struct node *findNode(int key)
{
    int index = hashFunction(key);
    struct hashEntry *temp = hashMap[index];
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
    if (head == NULL)
    {
        newnode->prev = NULL;
        newnode->next = NULL;
        head = newnode;
        tail = newnode;
    }
    else
    {
        head->prev = newnode;
        newnode->prev = NULL;
        newnode->next = head;
        head = newnode;
    }
}

void deleteNode(struct node *target)
{
    if (target->prev == NULL)
    {
        head = target->next;
    }
    else
    {
        target->prev->next = target->next;
    }

    if (target->next == NULL)
    {
        tail = target->prev;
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
    if (head == target)
    {
        return;
    }
    deleteNode(target);
    addToHead(target);
}

void removeHash(int key)
{
    int index = hashFunction(key);
    struct hashEntry *temp = hashMap[index];
    struct hashEntry *prev = NULL;

    while (temp != NULL)
    {
        if (temp->node->key == key)
        {
            if (prev == NULL)
            {
                hashMap[index] = temp->next;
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
    if (cacheCreated)
    {
        printf("Cache already created\n");
        return;
    }

    if (newCapacity <= 0)
    {
        printf("Invalid Capacity\n");
        return;
    }

    capacity = newCapacity;
    cacheCreated = 1;
    printf("Cache created successfully! Capacity: %d\n", capacity);
}

void put(int key, char data[])
{
    if (!cacheCreated)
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
        if (capacityCount >= capacity)
        {
            struct node *oldTail = tail;
            int oldKey = oldTail->key;

            deleteNode(oldTail);
            removeHash(oldKey);

            free(oldTail);
            capacityCount--;
        }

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

        if (insertHash(key, newnode))
        {
            addToHead(newnode);
            capacityCount++;
        }
        else
        {
            free(newnode);
            printf("Memory allocation failed\n");
        }
    }
}

void get(int key)
{
    if (!cacheCreated)
    {
        printf("Please create cache first\n");
        return;
    }

    struct node *result = findNode(key);

    if (result != NULL)
    {
        printf("%s\n", result->data);
        moveToHead(result);
    }
    else
    {
        printf("NULL\n");
    }
}

void freeCache()
{
    struct node *temp = head;

    while (temp != NULL)
    {
        struct node *nextNode = temp->next;
        free(temp);
        temp = nextNode;
    }

    for (int i = 0; i < TABLE_SIZE; i++)
    {
        struct hashEntry *entry = hashMap[i];

        while (entry != NULL)
        {
            struct hashEntry *nextEntry = entry->next;
            free(entry);
            entry = nextEntry;
        }

        hashMap[i] = NULL;
    }

    head = NULL;
    tail = NULL;
    capacityCount = 0;
}