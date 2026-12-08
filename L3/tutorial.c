// Part 1 threads

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HANDLE_ERR(func)                                                       \
  ({                                                                           \
    int __res = func;                                                          \
    if (__res) {                                                               \
      fprintf(stderr, "%s: %s\n", #func, strerror(__res));                     \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  })

// 1. Описываем коробку с данными для одного потока
typedef struct {
  pthread_t tid;
  int max_n;    // Входные данные
  long sum_res; // Выходные данные (способ без malloc внутри потока)
} worker_t;

// 2. Функция потока
void *calc_sum(void *void_arg) {
  worker_t *data = (worker_t *)void_arg; // Приводим void* к нашему типу

  long total = 0;
  for (int i = 1; i <= data->max_n; i++) {
    total += i;
  }

  data->sum_res = total; // Записываем ответ в свою ячейку массива
  return NULL;
}

int main() {
  int count = 3;
  worker_t workers[3];

  // 3. Готовим данные и запускаем потоки
  for (int i = 0; i < count; i++) {
    workers[i].max_n = (i + 1) * 100; // 100, 200, 300
    HANDLE_ERR(pthread_create(&workers[i].tid, NULL, calc_sum, &workers[i]));
  }

  // 4. Ждём завершения каждого потока по очереди
  for (int i = 0; i < count; i++) {
    HANDLE_ERR(pthread_join(workers[i].tid, NULL));
    printf("Поток %d (до %d) посчитал: %ld\n", i, workers[i].max_n,
           workers[i].sum_res);
  }

  return 0;
}

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define HANDLE_ERR(func)                                                       \
  ({                                                                           \
    int __res = func;                                                          \
    if (__res) {                                                               \
      fprintf(stderr, "%s: %s\n", #func, strerror(__res));                     \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  })

typedef struct {
  pthread_t tid;
  int n;
  int res;
  unsigned int seed;
} worker_t;

void *find_max(void *void_arg) {
  worker_t *data = (worker_t *)void_arg;

  int max = -1;
  for (int i = 0; i < data->n; i++) {
    int val = rand_r(&data->seed) % 1000;
    if (val > max) {
      max = val;
    }
  }

  data->res = max;
  return NULL;
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "Usage: %s <threads_n> <n>\n", argv[0]);
    exit(EXIT_FAILURE);
  }

  int threads_n = atoi(argv[1]);
  int n = atoi(argv[2]);

  if (threads_n <= 0 || n <= 0) {
    fprintf(stderr, "Both arguments must be > 0\n");
    exit(EXIT_FAILURE);
  }

  worker_t *workers = malloc(sizeof(worker_t) * threads_n);
  if (workers == NULL) {
    perror("malloc");
    exit(EXIT_FAILURE);
  }

  srand(time(NULL));
  for (int i = 0; i < threads_n; i++) {
    workers[i].seed = rand();
    workers[i].n = n;
    HANDLE_ERR(pthread_create(&workers[i].tid, NULL, find_max, &workers[i]));
  }

  int global_max = -1;
  for (int i = 0; i < threads_n; i++) {
    HANDLE_ERR(pthread_join(workers[i].tid, NULL));
    printf("Поток %d нашёл максимум: %d\n", i, workers[i].res);
    if (workers[i].res > global_max) {
      global_max = workers[i].res;
    }
  }

  printf("Общий максимум: %d\n", global_max);
  free(workers);
  return 0;
}

// Part 2 detached threads and mutexes

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define HANDLE_ERR(func)                                                       \
  ({                                                                           \
    int __res = func;                                                          \
    if (__res) {                                                               \
      fprintf(stderr, "%s: %s\n", #func, strerror(__res));                     \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  })

// 1. ОБЩАЯ ПАМЯТЬ (одна на всех, поэтому внутри лежат мьютексы)
typedef struct {
  int counter;         // Общий счётчик
  int active_threads;  // Сколько потоков ещё работает
  pthread_mutex_t mtx; // Замок для защиты обоих полей выше
} shared_t;

// 2. ЛИЧНЫЕ ДАННЫЕ ПОТОКА (у каждого своя коробка)
typedef struct {
  pthread_t tid;
  int id;           // Личный номер потока (не требует мьютекса)
  shared_t *shared; // УКАЗАТЕЛЬ на общую память!
} worker_t;

// 3. Функция потока
void *worker_func(void *void_arg) {
  worker_t *data = (worker_t *)void_arg;

  // Увеличиваем общий счётчик 1000 раз
  for (int i = 0; i < 1000; i++) {
    pthread_mutex_lock(&data->shared->mtx); // Закрыли замок
    data->shared->counter++; // Безопасно изменили общую переменную
    pthread_mutex_unlock(&data->shared->mtx); // Открыли замок
  }

  printf("Поток #%d закончил работу.\n", data->id);

  // Сообщаем main, что одним активным потоком стало меньше
  pthread_mutex_lock(&data->shared->mtx);
  data->shared->active_threads--;
  pthread_mutex_unlock(&data->shared->mtx);

  return NULL; // После return ОС сама очистит память потока, т.к. он detached
}

int main() {
  int k = 4;

  // Инициализируем общую структуру
  shared_t shared;
  shared.counter = 0;
  shared.active_threads = k;
  HANDLE_ERR(pthread_mutex_init(&shared.mtx, NULL));

  // Настраиваем атрибут PTHREAD_CREATE_DETACHED
  pthread_attr_t attr;
  HANDLE_ERR(pthread_attr_init(&attr));
  HANDLE_ERR(pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED));

  worker_t *workers = malloc(sizeof(worker_t) * k);
  if (!workers) {
    perror("malloc");
    exit(EXIT_FAILURE);
  }

  // Запускаем потоки (передаём &attr вместо NULL!)
  for (int i = 0; i < k; i++) {
    workers[i].id = i + 1;
    workers[i].shared =
        &shared; // Все потоки получают адрес ОДНОЙ структуры shared
    HANDLE_ERR(
        pthread_create(&workers[i].tid, &attr, worker_func, &workers[i]));
  }

  // Объект атрибутов больше не нужен после создания потоков
  HANDLE_ERR(pthread_attr_destroy(&attr));

  // Ждём завершения без pthread_join (проверяем счётчик активных потоков)
  while (1) {
    pthread_mutex_lock(&shared.mtx);
    int left = shared.active_threads;
    pthread_mutex_unlock(&shared.mtx);

    if (left == 0) {
      break; // Все потоки отработали
    }
    usleep(50000); // Спим 50 мс, чтобы не грузить процессор
  }

  printf("Готово! Итоговый счётчик: %d (ожидалось %d)\n", shared.counter,
         k * 1000);

  // Уборка ресурсов
  HANDLE_ERR(pthread_mutex_destroy(&shared.mtx));
  free(workers);
  return 0;
}

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define HANDLE_ERR(func)                                                       \
  ({                                                                           \
    int __res = func;                                                          \
    if (__res) {                                                               \
      fprintf(stderr, "%s: %s\n", #func, strerror(__res));                     \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  })

typedef struct {
  int total_coins;
  int finished_threads;
  pthread_mutex_t mtx;
} shared_t;

typedef struct {
  pthread_t tid;
  unsigned int seed;
  int n; // Передаём n в личную структуру, чтобы не читать shared->n без
         // мьютекса
  shared_t *shared;
} worker_t;

void *flip_coins(void *void_arg) {
  worker_t *data = (worker_t *)void_arg;

  for (int i = 0; i < data->n; i++) {
    // Вычисление (рандом) делаем ВНЕ критической секции, чтобы не тормозить
    // другие потоки
    int result = rand_r(&data->seed) % 2;
    if (result == 1) {
      pthread_mutex_lock(&data->shared->mtx);
      data->shared->total_coins++;
      pthread_mutex_unlock(&data->shared->mtx);
    }
  }

  // Сообщаем main, что поток завершил работу
  pthread_mutex_lock(&data->shared->mtx);
  data->shared->finished_threads++;
  pthread_mutex_unlock(&data->shared->mtx);

  return NULL; // После return ОС сама очистит память потока (он DETACHED)
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "Usage: %s <k> <n>\n", argv[0]);
    exit(EXIT_FAILURE);
  }

  int k = atoi(argv[1]);
  int n = atoi(argv[2]);

  if (k <= 0 || n <= 0) {
    fprintf(stderr, "Arguments k and n must be > 0\n");
    exit(EXIT_FAILURE);
  }

  shared_t shared;
  shared.total_coins = 0;
  shared.finished_threads = 0;
  HANDLE_ERR(pthread_mutex_init(&shared.mtx, NULL));

  pthread_attr_t attr;
  HANDLE_ERR(pthread_attr_init(&attr));
  HANDLE_ERR(pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED));

  worker_t *workers = malloc(sizeof(worker_t) * k);
  if (!workers) {
    perror("malloc");
    exit(EXIT_FAILURE);
  }

  srand(time(NULL)); // Инициализируем генератор один раз до запуска потоков
  for (int i = 0; i < k; i++) {
    workers[i].seed = rand(); // Уникальный seed для каждого потока
    workers[i].n = n;
    workers[i].shared = &shared;
    HANDLE_ERR(pthread_create(&workers[i].tid, &attr, flip_coins, &workers[i]));
  }

  HANDLE_ERR(pthread_attr_destroy(&attr));

  // Ждём завершения всех потоков без pthread_join
  while (1) {
    pthread_mutex_lock(&shared.mtx);
    int done = shared.finished_threads;
    pthread_mutex_unlock(&shared.mtx);

    if (done == k) {
      break;
    }
    usleep(100000); // Спим 100 мс
  }

  printf("Всего выпало орлов (total_coins): %d из %d бросков\n",
         shared.total_coins, k * n);

  HANDLE_ERR(pthread_mutex_destroy(&shared.mtx));
  free(workers);
  return 0;
}

// Part 3 signals
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define HANDLE_ERR(func)                                                       \
  ({                                                                           \
    int __res = func;                                                          \
    if (__res) {                                                               \
      fprintf(stderr, "%s: %s\n", #func, strerror(__res));                     \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  })

// Общая структура для связи потока сигналов и main
typedef struct {
  sigset_t *mask;
  int step;
  int stop;
  int value;
  pthread_mutex_t mtx;
} shared_t;

// Выделенный поток для обработки сигналов
void *signal_worker(void *void_arg) {
  shared_t *data = (shared_t *)void_arg;
  int signo;

  while (1) {
    HANDLE_ERR(sigwait(data->mask, &signo));

    if (signo == SIGINT) {
      pthread_mutex_lock(&data->mtx);
      data->stop = 1;
      pthread_mutex_unlock(&data->mtx);
      break; // Выходим из while (1) только по SIGINT
    } else if (signo == SIGUSR1) {
      pthread_mutex_lock(&data->mtx);
      data->step++;
      printf("\n[Signal] SIGUSR1: step = %d\n", data->step);
      pthread_mutex_unlock(&data->mtx);
    } else if (signo == SIGUSR2) {
      pthread_mutex_lock(&data->mtx);
      data->step = 1;
      printf("\n[Signal] SIGUSR2: step сброшен в 1\n");
      pthread_mutex_unlock(&data->mtx);
    }
  }

  return NULL;
}

int main() {

  sigset_t mask;
  sigemptyset(&mask);
  sigaddset(&mask, SIGINT);
  sigaddset(&mask, SIGUSR1);
  sigaddset(&mask, SIGUSR2);
  HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));

  shared_t shared = {.mask = &mask,
                     .step = 1,
                     .stop = 0,
                     .mtx = PTHREAD_MUTEX_INITIALIZER,
                     .value = 0};

  pthread_t sig_tid;
  HANDLE_ERR(pthread_create(&sig_tid, NULL, signal_worker, &shared));

  while (1) {
    pthread_mutex_lock(&shared.mtx);
    if (shared.stop == 1) {
      pthread_mutex_unlock(&shared.mtx);
      break;
    }
    shared.value += shared.step;
    int current = shared.value;
    pthread_mutex_unlock(&shared.mtx);

    printf("Value: %d (PID: %d)\n", current, getpid());
    sleep(1);
  }

  HANDLE_ERR(pthread_join(sig_tid, NULL));
  HANDLE_ERR(pthread_mutex_destroy(&shared.mtx));
  printf("Программа успешно завершена.\n");
  return 0;
}