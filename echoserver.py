# echo_server.py
# A simple HTTP server in Python that dumps request method, path, headers, and body

from http.server import HTTPServer, BaseHTTPRequestHandler

class DumpHandler(BaseHTTPRequestHandler):
    def _dump_request(self):
        """
        Prints the incoming HTTP request details: client address, method, path, headers, and body if present.
        """
        print("\n----- Request Start -----")
        print(f"Client Address: {self.client_address}")
        print(f"Request Method: {self.command}")
        print(f"Request Path: {self.path}")
        print("Headers:")
        for header, value in self.headers.items():
            print(f"  {header}: {value}")

        # Read and print body if present
        content_length = int(self.headers.get('Content-Length', 0))
        if content_length:
            body = self.rfile.read(content_length)
            try:
                decoded = body.decode('utf-8')
            except UnicodeDecodeError:
                decoded = repr(body)
            print("Body:")
            print(decoded)
        print("----- Request End -----\n")

    def do_GET(self):
        self._dump_request()
        self.send_response(200)
        self.send_header('Content-Type', 'text/plain; charset=utf-8')
        self.end_headers()
        response = f"Echo GET: {self.path}\n"
        self.wfile.write(response.encode('utf-8'))

    def do_POST(self):
        self._dump_request()
        self.send_response(200)
        self.send_header('Content-Type', 'text/plain; charset=utf-8')
        self.end_headers()
        response = f"Echo POST: {self.path}\n"
        self.wfile.write(response.encode('utf-8'))


def run(host='127.0.0.1', port=8000):
    """
    Runs the HTTP server on the specified host and port.
    """
    server_address = (host, port)
    httpd = HTTPServer(server_address, DumpHandler)
    print(f"HTTP dump server running on http://{host}:{port}")
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down server.")
        httpd.server_close()


if __name__ == '__main__':
    run()
