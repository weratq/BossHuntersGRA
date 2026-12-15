from fastapi import FastAPI
from pydantic import BaseModel
from typing import List
from datetime import datetime, timedelta
import asyncio

app = FastAPI(title="Matchmaking Backend")

# In-memory storage for server statuses
servers_storage: dict = {}
# Track last update time for each server
last_update_time: dict = {}

# Server data model
class ServerStatus(BaseModel):
    server_id: str
    ip: str
    port: int
    player_count: int
    max_players: int = 100

class ServerResponse(BaseModel):
    server_id: str
    ip: str
    port: int
    player_count: int
    max_players: int
    available: bool

class StatusResponse(BaseModel):
    servers: List[ServerResponse]

# Constants
SERVER_TIMEOUT_SECONDS = 30  # Mark server offline if no update for 30 seconds

@app.post("/servers/register")
async def register_server(status: ServerStatus):
    """
    Game servers send their status to this endpoint.
    Called periodically by each game server (every 5-10 seconds).
    """
    servers_storage[status.server_id] = status
    last_update_time[status.server_id] = datetime.now()
    
    return {
        "status": "registered",
        "server_id": status.server_id,
        "timestamp": datetime.now().isoformat()
    }

@app.get("/servers/status", response_model=StatusResponse)
async def get_servers_status():
    """
    Returns all available game servers with their current status.
    Called by UE5 client to get list of servers and player counts.
    """
    current_time = datetime.now()
    servers_list = []
    
    for server_id, server_data in servers_storage.items():
        # Check if server is still alive (received update recently)
        last_update = last_update_time.get(server_id, current_time)
        is_available = (current_time - last_update).total_seconds() < SERVER_TIMEOUT_SECONDS
        
        servers_list.append(ServerResponse(
            server_id=server_id,
            ip=server_data.ip,
            port=server_data.port,
            player_count=server_data.player_count,
            max_players=server_data.max_players,
            available=is_available
        ))
    
    # Sort by player count (ascending) for better distribution
    servers_list.sort(key=lambda s: s.player_count)
    
    return StatusResponse(servers=servers_list)

@app.get("/health")
async def health_check():
    """Backend health check endpoint"""
    return {
        "status": "healthy",
        "timestamp": datetime.now().isoformat(),
        "servers_count": len(servers_storage)
    }

@app.on_event("startup")
async def startup_event():
    print("✅ Matchmaking Backend started")
    print(f"Server timeout set to: {SERVER_TIMEOUT_SECONDS} seconds")

@app.on_event("shutdown")
async def shutdown_event():
    print("❌ Matchmaking Backend shutdown")
