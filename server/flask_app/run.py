import os
from waitress import serve
from app import create_app

if __name__ == "__main__":
    application = create_app()
    host = os.getenv("SERVER_HOST", "127.0.0.1")
    port = int(application.config["SERVER_PORT"])
    print(f"Web dashboard: http://{host}:{port}/", flush=True)
    print("Read-only web via ASP.NET Core API. No direct database connection.", flush=True)
    serve(application, host=host, port=port, threads=4)
