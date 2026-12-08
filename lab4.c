
#include <stdio.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define VARIANT 5
#define EXPERIMENT 1

#define RESOURCE_COUNT 3
#define WORKER_COUNT 5
#define USER_COUNT 3

#define SIGNAL_DELAY_MS 700
#define RESOURCE_WORK_MS 1000
#define RESOURCE_PAUSE_MS 500

#define PRINT_LINE_DELAY_MS 100
#define PRINT_PAUSE_MS 500

#if EXPERIMENT < 1 || EXPERIMENT > 4
#error Invalid experiment number
#endif

static SemaphoreHandle_t xBinarySemaphore = NULL;
static SemaphoreHandle_t xCountingSemaphore = NULL;
static SemaphoreHandle_t xPrinterMutex = NULL;

static uint32_t activeWorkers = 0;

/* ==========================================
   Experiment 1: Binary Semaphore
   ========================================== */

static void vSender(void* arg)
{
    (void)arg;

    for (;;)
    {
        vTaskDelay(pdMS_TO_TICKS(SIGNAL_DELAY_MS));

        taskENTER_CRITICAL();

        printf("[Sender] Signal sent | Tick: %llu\n",
            (unsigned long long)xTaskGetTickCount());

        taskEXIT_CRITICAL();

        xSemaphoreGive(xBinarySemaphore);
    }
}

static void vReceiver(void* arg)
{
    (void)arg;

    for (;;)
    {
        if (xSemaphoreTake(
            xBinarySemaphore,
            portMAX_DELAY) == pdTRUE)
        {
            taskENTER_CRITICAL();

            printf("[Receiver] Signal received | Tick: %llu\n",
                (unsigned long long)xTaskGetTickCount());

            taskEXIT_CRITICAL();
        }
    }
}

/* ==========================================
   Experiment 2: Counting Semaphore
   ========================================== */

static void vWorker(void* arg)
{
    unsigned int id = (unsigned int)(uintptr_t)arg;

    for (;;)
    {
        taskENTER_CRITICAL();

        printf("[Worker%u] Waiting for resource\n", id);

        taskEXIT_CRITICAL();

        if (xSemaphoreTake(
            xCountingSemaphore,
            portMAX_DELAY) == pdTRUE)
        {
            taskENTER_CRITICAL();

            activeWorkers++;

            configASSERT(activeWorkers <= RESOURCE_COUNT);

            printf(
                "[Worker%u] Resource acquired | "
                "Active: %u/%u | Tick: %llu\n",
                id,
                (unsigned int)activeWorkers,
                RESOURCE_COUNT,
                (unsigned long long)xTaskGetTickCount()
            );

            taskEXIT_CRITICAL();

            /* Simulate resource usage. */
            vTaskDelay(pdMS_TO_TICKS(RESOURCE_WORK_MS));

            taskENTER_CRITICAL();

            activeWorkers--;

            printf(
                "[Worker%u] Resource released | "
                "Active: %u/%u | Tick: %llu\n",
                id,
                (unsigned int)activeWorkers,
                RESOURCE_COUNT,
                (unsigned long long)xTaskGetTickCount()
            );

            taskEXIT_CRITICAL();

            xSemaphoreGive(xCountingSemaphore);
        }

        vTaskDelay(pdMS_TO_TICKS(RESOURCE_PAUSE_MS));
    }
}

/* ==========================================
   Experiments 3 and 4: Printer
   ========================================== */

static void printDocument(
    unsigned int userId,
    unsigned int documentId)
{
    taskENTER_CRITICAL();

    printf(
        "[User%u] Document %u: Printing started\n",
        userId, documentId
    );

    taskEXIT_CRITICAL();

    vTaskDelay(pdMS_TO_TICKS(PRINT_LINE_DELAY_MS));

    taskENTER_CRITICAL();

    printf(
        "[User%u] Document %u: Printing page\n",
        userId, documentId
    );

    taskEXIT_CRITICAL();

    vTaskDelay(pdMS_TO_TICKS(PRINT_LINE_DELAY_MS));

    taskENTER_CRITICAL();

    printf(
        "[User%u] Document %u: Printing finished\n",
        userId, documentId
    );

    taskEXIT_CRITICAL();
}

static void vUser(void* arg)
{
    unsigned int id = (unsigned int)(uintptr_t)arg;
    unsigned int documentId = 0;

    for (;;)
    {
        documentId++;

#if EXPERIMENT == 4

        /* Exclusive access to the shared printer. */
        if (xSemaphoreTake(
            xPrinterMutex,
            portMAX_DELAY) == pdTRUE)
        {
            printDocument(id, documentId);

            xSemaphoreGive(xPrinterMutex);
        }

#else

        /* Printing without mutex protection. */
        printDocument(id, documentId);

#endif

        vTaskDelay(pdMS_TO_TICKS(PRINT_PAUSE_MS));
    }
}

/* ==========================================
   Laboratory entry point
   ========================================== */

void lab4_start(void)
{
    BaseType_t result;

    printf("RTOS Laboratory Work 4\n");
    printf("Variant: %d\n", VARIANT);
    printf("Experiment: %d\n", EXPERIMENT);

#if EXPERIMENT == 1

    printf("Mode: Binary Semaphore\n");
    printf("Signal interval: %d ms\n\n", SIGNAL_DELAY_MS);

    xBinarySemaphore = xSemaphoreCreateBinary();

    configASSERT(xBinarySemaphore != NULL);

    result = xTaskCreate(
        vSender, "Sender", 1024, NULL, 1, NULL
    );

    configASSERT(result == pdPASS);

    result = xTaskCreate(
        vReceiver, "Receiver", 1024, NULL, 2, NULL
    );

    configASSERT(result == pdPASS);

#elif EXPERIMENT == 2

    printf("Mode: Counting Semaphore\n");
    printf("Workers: %d\n", WORKER_COUNT);
    printf("Available resources: %d\n\n", RESOURCE_COUNT);

    xCountingSemaphore = xSemaphoreCreateCounting(
        RESOURCE_COUNT,
        RESOURCE_COUNT
    );

    configASSERT(xCountingSemaphore != NULL);

    for (unsigned int i = 1; i <= WORKER_COUNT; i++)
    {
        char name[12];

        snprintf(name, sizeof(name), "Worker%u", i);

        result = xTaskCreate(
            vWorker,
            name,
            1024,
            (void*)(uintptr_t)i,
            1,
            NULL
        );

        configASSERT(result == pdPASS);
    }

#elif EXPERIMENT == 3 || EXPERIMENT == 4

    printf("Mode: Shared Printer\n");
    printf("Users: %d\n", USER_COUNT);

#if EXPERIMENT == 4

    printf("Mutex: ENABLED\n\n");

    xPrinterMutex = xSemaphoreCreateMutex();

    configASSERT(xPrinterMutex != NULL);

#else

    printf("Mutex: DISABLED\n\n");

#endif

    for (unsigned int i = 1; i <= USER_COUNT; i++)
    {
        char name[12];

        snprintf(name, sizeof(name), "User%u", i);

        result = xTaskCreate(
            vUser,
            name,
            1024,
            (void*)(uintptr_t)i,
            1,
            NULL
        );

        configASSERT(result == pdPASS);
    }

#endif

    vTaskStartScheduler();
}
