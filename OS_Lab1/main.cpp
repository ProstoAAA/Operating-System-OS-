
#include <iostream>
#include <pthread.h>
#include <string>
#include <unistd.h>

struct Event {
    int number;
    std::string message;

    Event(int n)
        : number(n), message("Information from event " + std::to_string(n)) {
    }
};

class Monitor {
private:
    pthread_mutex_t mutex;
    pthread_cond_t condition;

    Event* data = nullptr;
    bool ready = false;
    bool stopping = false;

public:
    Monitor() {
        pthread_mutex_init(&mutex, nullptr);
        pthread_cond_init(&condition, nullptr);
    }

    Monitor(const Monitor&) = delete;
    Monitor& operator=(const Monitor&) = delete;

    ~Monitor() {
        delete data;
        pthread_cond_destroy(&condition);
        pthread_mutex_destroy(&mutex);
    }

    bool putEvent(Event* newEvent) {
        pthread_mutex_lock(&mutex);

        while (ready && !stopping) {
            pthread_cond_wait(&condition, &mutex);
        }

        if (stopping) {
            pthread_mutex_unlock(&mutex);
            delete newEvent;
            return false;
        }

        data = newEvent;
        ready = true;

        std::cout << "[Producer] Event #" << newEvent->number
                  << " placed in the monitor." << std::endl;

        pthread_cond_signal(&condition);
        pthread_mutex_unlock(&mutex);

        return true;
    }

    Event* getEvent() {
        pthread_mutex_lock(&mutex);

        while (!ready && !stopping) {
            pthread_cond_wait(&condition, &mutex);
        }

        if (!ready) {
            pthread_mutex_unlock(&mutex);
            return nullptr;
        }

        Event* currentEvent = data;

        data = nullptr;
        ready = false;

        pthread_cond_signal(&condition);
        pthread_mutex_unlock(&mutex);

        return currentEvent;
    }

    void finish() {
        pthread_mutex_lock(&mutex);

        stopping = true;

        pthread_cond_broadcast(&condition);
        pthread_mutex_unlock(&mutex);
    }
};

struct ThreadData {
    Monitor* sharedMonitor;
    int totalEvents;
};

void handleEvent(const Event& currentEvent) {
    std::cout << "[Consumer] Received event #" 
              << currentEvent.number << std::endl;

    std::cout << "[Consumer] Processing: "
              << currentEvent.message << std::endl;
}

void* producerRoutine(void* argument) {
    ThreadData* threadData = static_cast<ThreadData*>(argument);

    for (int number = 1; number <= threadData->totalEvents; ++number) {
        sleep(1);

        Event* newEvent = new Event(number);

        if (!threadData->sharedMonitor->putEvent(newEvent)) {
            break;
        }
    }

    threadData->sharedMonitor->finish();

    std::cout << "[Producer] Finished sending events." << std::endl;

    return nullptr;
}

void* consumerRoutine(void* argument) {
    ThreadData* threadData = static_cast<ThreadData*>(argument);

    while (true) {
        Event* currentEvent = threadData->sharedMonitor->getEvent();

        if (currentEvent == nullptr) {
            break;
        }

        handleEvent(*currentEvent);

        delete currentEvent;
    }

    std::cout << "[Consumer] Finished processing events." << std::endl;

    return nullptr;
}

int main() {
    const int TOTAL_EVENTS = 5;

    Monitor sharedMonitor;
    ThreadData threadData{&sharedMonitor, TOTAL_EVENTS};

    pthread_t producer;
    pthread_t consumer;

    if (pthread_create(&producer, nullptr, producerRoutine, &threadData) != 0) {
        std::cerr << "[Error] Cannot create producer thread." << std::endl;
        return 1;
    }

    if (pthread_create(&consumer, nullptr, consumerRoutine, &threadData) != 0) {
        sharedMonitor.finish();
        pthread_join(producer, nullptr);

        std::cerr << "[Error] Cannot create consumer thread." << std::endl;
        return 1;
    }

    pthread_join(producer, nullptr);
    pthread_join(consumer, nullptr);

    std::cout << "[Main] All threads have been joined. Program completed."
              << std::endl;

    return 0;
}
