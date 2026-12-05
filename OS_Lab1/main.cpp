#include <iostream>
#include <pthread.h>
#include <string>
#include <unistd.h>

class Event {
public:
    int id;
    std::string payload;

    Event(int eventId)
        : id(eventId),
          payload("Event data #" + std::to_string(eventId)) {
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

    bool sendEvent(Event* event) {
        pthread_mutex_lock(&mutex);

        while (ready && !stopping) {
            pthread_cond_wait(&condition, &mutex);
        }

        if (stopping) {
            pthread_mutex_unlock(&mutex);
            delete event;
            return false;
        }

        data = event;
        ready = true;

        std::cout << "[Producer] Sent event #" 
                  << event->id << std::endl;

        pthread_cond_signal(&condition);
        pthread_mutex_unlock(&mutex);

        return true;
    }

    Event* receiveEvent() {
        pthread_mutex_lock(&mutex);

        while (!ready && !stopping) {
            pthread_cond_wait(&condition, &mutex);
        }

        if (!ready) {
            pthread_mutex_unlock(&mutex);
            return nullptr;
        }

        Event* receivedEvent = data;
        data = nullptr;
        ready = false;

        pthread_cond_signal(&condition);
        pthread_mutex_unlock(&mutex);

        return receivedEvent;
    }

    void close() {
        pthread_mutex_lock(&mutex);

        stopping = true;

        pthread_cond_broadcast(&condition);
        pthread_mutex_unlock(&mutex);
    }
};

struct ThreadArgs {
    Monitor* monitor;
    int eventCount;
};

void processEvent(const Event& event) {
    std::cout << "[Consumer] Processed event #"
              << event.id << " | Payload: "
              << event.payload << std::endl;
}

void* producerThread(void* arg) {
    ThreadArgs* threadArgs = static_cast<ThreadArgs*>(arg);

    for (int eventId = 1; eventId <= threadArgs->eventCount; ++eventId) {
        sleep(1);

        Event* newEvent = new Event(eventId);

        if (!threadArgs->monitor->sendEvent(newEvent)) {
            break;
        }
    }

    threadArgs->monitor->close();

    return nullptr;
}

void* consumerThread(void* arg) {
    ThreadArgs* threadArgs = static_cast<ThreadArgs*>(arg);

    while (true) {
        Event* receivedEvent = threadArgs->monitor->receiveEvent();

        if (receivedEvent == nullptr) {
            break;
        }

        processEvent(*receivedEvent);

        delete receivedEvent;
    }

    return nullptr;
}

int main() {
    const int EVENT_COUNT = 5;

    Monitor monitor;
    ThreadArgs threadArgs{&monitor, EVENT_COUNT};

    pthread_t producer;
    pthread_t consumer;

    int result = pthread_create(
        &consumer,
        nullptr,
        consumerThread,
        &threadArgs
    );

    if (result != 0) {
        std::cerr << "[Error] Failed to create consumer thread: "
                  << result << std::endl;
        return 1;
    }

    result = pthread_create(
        &producer,
        nullptr,
        producerThread,
        &threadArgs
    );

    if (result != 0) {
        monitor.close();
        pthread_join(consumer, nullptr);

        std::cerr << "[Error] Failed to create producer thread: "
                  << result << std::endl;
        return 1;
    }

    pthread_join(producer, nullptr);
    pthread_join(consumer, nullptr);

    std::cout << "[Main] Program finished successfully." << std::endl;

    return 0;
}
