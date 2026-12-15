import httpx
import asyncio
import os
import random
from datetime import datetime

# Get configuration from environment variables
BACKEND_URL = os.getenv("BACKEND_URL", "http://localhost:8000")
SERVER_IP = os.getenv("SERVER_IP", "127.0.0.1")
SERVER_PORT = int(os.getenv("SERVER_PORT", "7777"))
SERVER_ID = os.getenv("SERVER_ID", "server-1")
MAX_PLAYERS = int(os.getenv("MAX_PLAYERS", "100"))
UPDATE_INTERVAL = int(os.getenv("UPDATE_INTERVAL", "5"))  # seconds

class GameServerEmulator:
    def __init__(self):
        self.server_id = SERVER_ID
        self.ip = SERVER_IP
        self.port = SERVER_PORT
        self.max_players = MAX_PLAYERS
        self.player_count = random.randint(5, 50)  # Random initial player count
        self.direction = random.choice([1, -1])  # Random direction of change
        
    async def send_status(self):
        """Send server status to backend"""
        payload = {
            "server_id": self.server_id,
            "ip": self.ip,
            "port": self.port,
            "player_count": self.player_count,
            "max_players": self.max_players
        }
        
        try:
            async with httpx.AsyncClient() as client:
                response = await client.post(
                    f"{BACKEND_URL}/servers/register",
                    json=payload,
                    timeout=5.0
                )
                if response.status_code == 200:
                    print(f"[{self.server_id}] ✅ Status sent: {self.player_count}/{self.max_players} players")
                else:
                    print(f"[{self.server_id}] ⚠️ Backend responded with: {response.status_code}")
        except Exception as e:
            print(f"[{self.server_id}] ❌ Error sending status: {e}")
    
    async def simulate_players(self):
        """Simulate player count changes"""
        while True:
            await asyncio.sleep(UPDATE_INTERVAL)
            
            # Randomly change player count
            change = random.randint(-3, 5)
            self.player_count = max(0, min(self.max_players, self.player_count + change))
            
            await self.send_status()
    
    async def start(self):
        """Start the game server emulator"""
        print(f"🎮 Starting {self.server_id}")
        print(f"   IP: {self.ip}:{self.port}")
        print(f"   Max Players: {self.max_players}")
        print(f"   Backend: {BACKEND_URL}")
        print(f"   Update Interval: {UPDATE_INTERVAL}s")
        print()
        
        # Send initial status
        await self.send_status()
        
        # Start continuous simulation
        await self.simulate_players()

async def main():
    server = GameServerEmulator()
    await server.start()

if __name__ == "__main__":
    asyncio.run(main())
