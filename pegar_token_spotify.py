"""
VINYL POD - Pega o "refresh token" do Spotify (você só roda isto UMA vez).

Como usar (no computador, não no ESP32):
  1. Instale o Python 3 (python.org). No Windows, marque "Add Python to PATH".
  2. Abra o terminal nesta pasta e rode:   python pegar_token_spotify.py
  3. Cole o Client ID e o Client Secret do seu app do Spotify.
  4. O navegador abre: faça login e clique em "Concordo".
  5. O terminal mostra o REFRESH TOKEN. Copie para o config.h da placa principal.

No painel do Spotify, o Redirect URI do app precisa ser exatamente:
  http://127.0.0.1:8888/callback
"""
import base64
import http.server
import json
import secrets
import urllib.parse
import urllib.request
import webbrowser

REDIRECT_URI = "http://127.0.0.1:8888/callback"
ESCOPOS = "user-read-playback-state user-modify-playback-state user-read-currently-playing user-library-modify"

client_id = input("Client ID: ").strip()
client_secret = input("Client Secret: ").strip()
estado = secrets.token_urlsafe(16)

url_login = "https://accounts.spotify.com/authorize?" + urllib.parse.urlencode({
    "client_id": client_id,
    "response_type": "code",
    "redirect_uri": REDIRECT_URI,
    "scope": ESCOPOS,
    "state": estado,
    "show_dialog": "true",
})


def troca_codigo_por_token(codigo):
    credenciais = base64.b64encode(f"{client_id}:{client_secret}".encode()).decode()
    dados = urllib.parse.urlencode({
        "grant_type": "authorization_code",
        "code": codigo,
        "redirect_uri": REDIRECT_URI,
    }).encode()
    pedido = urllib.request.Request(
        "https://accounts.spotify.com/api/token",
        data=dados,
        headers={
            "Authorization": "Basic " + credenciais,
            "Content-Type": "application/x-www-form-urlencoded",
        },
    )
    with urllib.request.urlopen(pedido) as resposta:
        return json.load(resposta)


class Receptor(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        consulta = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
        if not self.path.startswith("/callback"):
            self.send_response(404)
            self.end_headers()
            return
        if consulta.get("state", [""])[0] != estado or "code" not in consulta:
            mensagem = "Algo deu errado: " + consulta.get("error", ["sem codigo"])[0]
        else:
            try:
                token = troca_codigo_por_token(consulta["code"][0])
                print("\n================ PRONTO! ================")
                print("Cole esta linha no config.h da placa principal:\n")
                print(f'#define SPOTIFY_REFRESH_TOKEN  "{token["refresh_token"]}"')
                print("\n=========================================\n")
                mensagem = "Pronto! Volte para o terminal e copie o refresh token."
            except Exception as erro:  # noqa: BLE001
                mensagem = f"Erro ao pegar o token: {erro}"
                print(mensagem)
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.end_headers()
        self.wfile.write(f"<h2>{mensagem}</h2>".encode("utf-8"))
        self.server.terminou = True

    def log_message(self, *args):
        pass


servidor = http.server.HTTPServer(("127.0.0.1", 8888), Receptor)
servidor.terminou = False
print("\nAbrindo o navegador para você entrar no Spotify...")
print("Se não abrir sozinho, copie este endereço no navegador:\n" + url_login + "\n")
webbrowser.open(url_login)
while not servidor.terminou:
    servidor.handle_request()
