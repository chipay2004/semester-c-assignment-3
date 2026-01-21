#!/usr/bin/env python3
"""
Basic Python Server for STOMP Assignment – Stage 3.3

IMPORTANT:
DO NOT CHANGE the server name or the basic protocol.
Students should EXTEND this server by implementing
the methods below.
"""

import socket
import sys
import threading
import sqlite3

SERVER_NAME = "STOMP_PYTHON_SQL_SERVER"  # DO NOT CHANGE!
DB_FILE = "stomp_server.db"              # DO NOT CHANGE!
SELECT = "SELECT"


def recv_null_terminated(sock: socket.socket) -> str:
    data = b""
    while True:
        chunk = sock.recv(1024)
        if not chunk:
            return ""
        data += chunk
        if b"\0" in data:
            msg, _ = data.split(b"\0", 1)
            return msg.decode("utf-8", errors="replace")


def init_database():
    conn = sqlite3.connect(DB_FILE)
    cursor = conn.cursor()
    cursor.execute("""
        CREATE TABLE IF NOT EXISTS users (
            username TEXT PRIMARY KEY,
            password TEXT NOT NULL,
            registration_date TEXT
        )
    """)
    cursor.execute("""
    CREATE TABLE IF NOT EXISTS LOGINS (
        login_id INTEGER PRIMARY KEY AUTOINCREMENT,
        Username TEXT NOT NULL,
        login_time TEXT,
        logout_time TEXT DEFAULT NULL,
        FOREIGN KEY (Username) REFERENCES users (username)
    )
    """)
    cursor.execute("""
        CREATE TABLE IF NOT EXISTS files (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            username TEXT NOT NULL,
            filename TEXT NOT NULL,
            game_channel TEXT,
            upload_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (username) REFERENCES users (username)
        )
    """)
    conn.commit()
    conn.close()



def execute_sql_command(sql_command: str, conn: sqlite3.Connection) -> str:
    try:
        cursor = conn.cursor()
        cursor.execute(sql_command)
        conn.commit() 
        return "200OK"
    except Exception as e:
        return f"ERROR: {str(e)}"

def readLine(curr: str)-> str:
    lineToRet = ""
    for item in curr:
        lineToRet += (str)(item) +"|"
    return lineToRet[0:len(lineToRet) - 1]


def execute_sql_query(sql_query: str, conn: sqlite3.Connection) -> str:
    try:
        cursor = conn.cursor()
        cursor.execute(sql_query)
        conn.commit()
        all = cursor.fetchall()

        if not all:
            return ""
        res = []
        for curr in all:
            currLine = readLine(curr)       
            res.append(currLine)
        return "\n".join(res)
    except Exception as e:
        return f"ERROR: {str(e)}"


def handle_client(client_socket: socket.socket, addr):
    print(f"[{SERVER_NAME}] Client connected from {addr}")

    try:
        conn = sqlite3.connect(DB_FILE)
        while True:
            message = recv_null_terminated(client_socket)
            if message == "":
                break

            print(f"[{SERVER_NAME}] Received:")
            print(message)
            msg = message.strip().upper()
            if "SELECT" in msg:
                res = execute_sql_query(message, conn)
            else:
                res = execute_sql_command(message, conn)
            client_socket.sendall((res + "\0").encode("utf-8"))
    except Exception as e:
        print(f"[{SERVER_NAME}] ERROR handling client {addr}: {e}")
    finally:
        try:
            conn.close()
            client_socket.close()
        except Exception:
            pass
        print(f"[{SERVER_NAME}] Client {addr} disconnected")


def start_server(host="127.0.0.1", port=7778):
    server_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
     
    try:
        init_database()
        server_socket.bind((host, port))
        server_socket.listen(5)
        print(f"[{SERVER_NAME}] Server started on {host}:{port}")
        print(f"[{SERVER_NAME}] Waiting for connections...")

        while True:
            client_socket, addr = server_socket.accept()
            t = threading.Thread(
                target=handle_client,
                args=(client_socket, addr),
                daemon=True
            )
            t.start()

    except KeyboardInterrupt:
        print(f"\n[{SERVER_NAME}] Shutting down server...")
    finally:
        try:
            server_socket.close()
        except Exception:
            pass


if __name__ == "__main__":
    port = 7778
    if len(sys.argv) > 1:
        raw_port = sys.argv[1].strip()
        try:
            port = int(raw_port)
        except ValueError:
            print(f"Invalid port '{raw_port}', falling back to default {port}")

    start_server(port=port)
