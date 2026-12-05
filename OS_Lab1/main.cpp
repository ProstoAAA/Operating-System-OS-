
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
          payload("Данные события №" + std::to_string(eventId)) {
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

    bool provide(Event* event) {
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

        std::cout << "Поставщик отправил событие №"
                  << event->id << std::endl;

        pthread_cond_signal(&condition);

        pthread_mutex_unlock(&mutex);

        return true;
    }

    Event* consume() {
        pthread_mutex_lock(&mutex);

        while (!ready && !stopping) {
            pthread_cond_wait(&condition, &mutex);
        }

        if (!ready) {
            pthread_mutex_unlock(&mutex);
            return nullptr;
        }

        Event* event = data;
        data = nullptr;
        ready = false;

        pthread_cond_signal(&condition);

        pthread_mutex_unlock(&mutex);

        return event;
    }

    void stop() {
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
    std::cout << "Потребитель обработал событие №"
              << event.id << " ("
              << event.payload << ")"
              << std::endl;
}

void* producer(void* arg) {
    ThreadArgs* args = static_cast<ThreadArgs*>(arg);

    for (int i = 1; i <= args->eventCount; ++i) {
        sleep(1);

        Event* event = new Event(i);

        if (!args->monitor->provide(event)) {
            break;
        }
    }

    args->monitor->stop();

    return nullptr;
}

void* consumer(void* arg) {
    ThreadArgs* args = static_cast<ThreadArgs*>(arg);

    while (true) {
        Event* event = args->monitor->consume();

        if (event == nullptr) {
            break;
        }

        processEvent(*event);

        delete event;
    }

    return nullptr;
}

int main() {
    const int EVENT_COUNT = 5;

    Monitor monitor;
    ThreadArgs args{&monitor, EVENT_COUNT};

    pthread_t producerThread;
    pthread_t consumerThread;

    int result = pthread_create(
        &consumerThread,
        nullptr,
        consumer,
        &args
    );

    if (result != 0) {
        std::cerr << "Ошибка создания consumer: "
                  << result << std::endl;
        return 1;
    }

    result = pthread_create(
        &producerThread,
        nullptr,
        producer,
        &args
    );

    if (result != 0) {
        monitor.stop();
        pthread_join(consumerThread, nullptr);

        std::cerr << "Ошибка создания producer: "
                  << result << std::endl;
        return 1;
    }

    pthread_join(producerThread, nullptr);
    pthread_join(consumerThread, nullptr);

    std::cout << "Работа программы завершена." << std::endl;

    return 0;
}
