# 🎮 Matchmaking Backend для UE5 Серверов

Простой FastAPI backend для управления статусом game servers и предоставления информации о доступных серверах клиентам.

## 🏗️ Архитектура

```
Game Servers → POST /servers/register → Backend
                                           ↓
                                      (In-Memory Storage)
                                           ↓
UE5 Client → GET /servers/status ← Returns list with IPs & player counts
```

## 📋 Компоненты

- **FastAPI Backend**: Получает статус от серверов, предоставляет информацию клиентам
- **3x Game Server Emulators**: Имитируют UE5 серверы, отправляют статус каждые N секунд
- **Docker Compose**: Единая сеть, легкое масштабирование

## 🚀 Быстрый старт

### Требования
- Docker
- Docker Compose

### Запуск

```bash
cd matchmaking-backend
docker-compose up --build
```

Backend будет доступен на: `http://localhost:8000`

## 📡 API Endpoints

### 1. Регистрация/Обновление статуса сервера

**Endpoint**: `POST /servers/register`

**Request**:
```json
{
  "server_id": "server-1",
  "ip": "172.20.0.3",
  "port": 7777,
  "player_count": 24,
  "max_players": 100
}
```

**Response**:
```json
{
  "status": "registered",
  "server_id": "server-1",
  "timestamp": "2024-01-15T10:30:45.123456"
}
```

### 2. Получить список всех серверов (для клиента)

**Endpoint**: `GET /servers/status`

**Response**:
```json
{
  "servers": [
    {
      "server_id": "server-1",
      "ip": "172.20.0.3",
      "port": 7777,
      "player_count": 24,
      "max_players": 100,
      "available": true
    },
    {
      "server_id": "server-2",
      "ip": "172.20.0.4",
      "port": 7778,
      "player_count": 45,
      "max_players": 100,
      "available": true
    },
    {
      "server_id": "server-3",
      "ip": "172.20.0.5",
      "port": 7779,
      "player_count": 99,
      "max_players": 100,
      "available": false
    }
  ]
}
```

### 3. Health Check

**Endpoint**: `GET /health`

**Response**:
```json
{
  "status": "healthy",
  "timestamp": "2024-01-15T10:30:45.123456",
  "servers_count": 3
}
```

## 🛠️ Конфигурация

### Backend

Переменные окружения в `docker-compose.yml`:
- `PYTHONUNBUFFERED=1` - вывод логов без буферизации

### Game Servers

Переменные окружения для каждого эмулятора:
- `BACKEND_URL` - URL backend'а (например: `http://backend:8000`)
- `SERVER_IP` - IP адрес сервера в сети Docker
- `SERVER_PORT` - Port сервера
- `SERVER_ID` - Уникальный ID сервера
- `MAX_PLAYERS` - Максимум игроков (по умолчанию: 100)
- `UPDATE_INTERVAL` - Интервал отправки статуса в секундах (по умолчанию: 5)

## 📊 Особенности

✅ **In-Memory хранилище** - быстрое, подходит для matchmaking  
✅ **Автоматическое отключение offline серверов** - если не обновили за 30 сек  
✅ **Сортировка по player count** - клиент получит серверы отсортированные по загруженности  
✅ **Docker Compose** - готово к запуску в один команде  
✅ **Эмуляторы серверов** - для тестирования без реальных UE5 серверов  

## 🔧 Для реальных UE5 серверов

Замени `game-server-emulator/server.py` на HTTP клиент в C++ коде твоего UE5 сервера:

```cpp
// Example in C++ (UE5)
void SendServerStatus()
{
    FHttpModule& HttpModule = FHttpModule::Get();
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = HttpModule.CreateRequest();
    
    Request->SetURL(TEXT("http://backend:8000/servers/register"));
    Request->SetVerb(TEXT("POST"));
    Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    
    FString JsonPayload = TEXT(R"({
        "server_id": "server-1",
        "ip": "172.20.0.3",
        "port": 7777,
        "player_count": 24,
        "max_players": 100
    })");
    
    Request->SetContentAsString(JsonPayload);
    Request->ProcessRequest();
}
```

## 📈 Масштабирование

Чтобы добавить новый сервер в `docker-compose.yml`:

```yaml
  game-server-4:
    build: ./game-server-emulator
    networks:
      - matchmaking-network
    environment:
      - BACKEND_URL=http://backend:8000
      - SERVER_IP=172.20.0.6
      - SERVER_PORT=7780
      - SERVER_ID=server-4
      - PYTHONUNBUFFERED=1
```

Затем: `docker-compose up -d`

## 🧪 Тестирование

```bash
# Health check
curl http://localhost:8000/health

# Get servers status
curl http://localhost:8000/servers/status

# View API docs (Swagger UI)
open http://localhost:8000/docs
```

## 📝 Логи

```bash
# Все логи
docker-compose logs -f

# Только backend
docker-compose logs -f backend

# Только game servers
docker-compose logs -f game-server-1
```

## ⚙️ Параметры сервера

Текущие таймауты в `backend/app.py`:
- **SERVER_TIMEOUT_SECONDS = 30** - сервер считается offline, если не обновил статус за 30 секунд

Эмуляторы отправляют статус каждые 5 секунд (настраивается через `UPDATE_INTERVAL`).

---

Ready to rock! 🚀 Запускай `docker-compose up --build` и тестируй! 🎮
