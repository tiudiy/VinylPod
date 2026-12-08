// Página de configuração do Vinyl Pod (servida pela própria placa).
// Abre no celular: na rede "VinylPod-XXXX" (192.168.4.1) ou em http://vinylpod.local
#pragma once

const char PAGINA_WEB[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="pt-BR"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Vinyl Pod</title>
<style>
:root{--f:#111418;--c:#1b2026;--l:#2a3139;--t:#eef1f4;--s:#9aa5b1;--v:#1ed760;--a:#ffb020;--e:#ff5c5c}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--f);color:var(--t)}
main{max-width:520px;margin:0 auto;padding:16px 14px 60px}
h1{font-size:22px;margin:6px 0 2px;display:flex;align-items:center;gap:10px}
.disco{width:30px;height:30px;border-radius:50%;background:radial-gradient(circle,#c33 0 28%,#111 29% 100%);box-shadow:0 0 0 2px #333}
.sub{color:var(--s);margin:0 0 14px;font-size:14px}
.card{background:var(--c);border:1px solid var(--l);border-radius:14px;padding:14px;margin:12px 0}
.card h2{font-size:17px;margin:0 0 4px;display:flex;justify-content:space-between;align-items:center}
.etq{font-size:12px;padding:2px 8px;border-radius:99px;background:var(--l);color:var(--s)}
.ok{background:#173d25;color:var(--v)}.pend{background:#46340f;color:var(--a)}
p,li{color:var(--s);font-size:14px;line-height:1.45}ol{padding-left:20px;margin:6px 0}
label{display:block;font-size:13px;color:var(--s);margin:10px 0 4px}
input,select{width:100%;padding:11px;border-radius:10px;border:1px solid var(--l);background:#0d1014;color:var(--t);font-size:16px}
button{width:100%;margin-top:12px;padding:12px;border:0;border-radius:10px;background:var(--v);color:#04150a;font-weight:700;font-size:16px}
button.sec{background:var(--l);color:var(--t)}button.perigo{background:#3a1717;color:var(--e)}
.linha{display:flex;gap:8px}.linha>*{flex:1}
.copiar{display:flex;gap:8px;align-items:center}.copiar code{flex:1;background:#0d1014;border:1px solid var(--l);padding:10px;border-radius:10px;font-size:13px;word-break:break-all}
.copiar button{width:auto;margin:0;padding:10px 12px}
.rede{display:flex;justify-content:space-between;padding:10px;border:1px solid var(--l);border-radius:10px;margin-top:6px;cursor:pointer}
.rede.sel{border-color:var(--v)}
.msg{font-size:14px;margin-top:10px;min-height:1em}.msg.e{color:var(--e)}.msg.k{color:var(--v)}
.medidor{height:10px;background:#0d1014;border-radius:99px;overflow:hidden;margin-top:6px}.medidor div{height:100%;background:var(--v);width:0}
.info{display:grid;grid-template-columns:auto 1fr;gap:4px 12px;font-size:14px}.info span:nth-child(odd){color:var(--s)}
details summary{cursor:pointer;color:var(--s);font-size:14px;margin-top:10px}
.oculto{display:none}
</style></head><body><main>
<h1><span class="disco"></span>Vinyl Pod</h1>
<p class="sub" id="resumo">Carregando...</p>

<div class="card" id="cWifi">
  <h2>1. Wi-Fi <span class="etq" id="eWifi">...</span></h2>
  <p>Escolha a rede da sua casa (2,4 GHz). O aparelho reinicia e entra nela.</p>
  <button class="sec" onclick="procurar()">Procurar redes</button>
  <div id="redes"></div>
  <label>Nome da rede</label><input id="ssid" autocomplete="off">
  <label>Senha</label><input id="senha" type="password" placeholder="deixe vazio para manter a atual">
  <button onclick="salvarWifi()">Salvar e conectar</button>
  <div class="msg" id="mWifi"></div>
</div>

<div class="card" id="cSpot">
  <h2>2. Spotify <span class="etq" id="eSpot">...</span></h2>
  <p id="avisoAp" class="oculto"><b>Primeiro conecte o Wi-Fi.</b> O login no Spotify precisa de internet, então ele é feito depois que o aparelho entrar na sua rede. Você já pode preencher o Client ID e o Client secret.</p>
  <ol>
    <li>Entre em <b>developer.spotify.com/dashboard</b> e crie um app (Create app). Marque <b>Web API</b>.</li>
    <li>Em <b>Redirect URIs</b>, cole este endereço e clique em Add:</li>
  </ol>
  <div class="copiar"><code id="redir"></code><button class="sec" onclick="copiar('redir')">Copiar</button></div>
  <ol start="3"><li>Salve o app, abra Settings e copie o <b>Client ID</b> e o <b>Client secret</b> para cá.</li></ol>
  <label>Client ID</label><input id="cid" autocomplete="off">
  <label>Client secret</label><input id="csec" type="password" placeholder="deixe vazio para manter o atual" autocomplete="off">
  <button onclick="salvarSpotify()">Salvar e entrar no Spotify</button>
  <div id="passoCodigo" class="oculto">
    <p><b>4.</b> Na página do Spotify, faça login e toque em <b>Concordo</b>. Depois ela vai abrir uma página que <b>não carrega</b> (endereço começando com 127.0.0.1). Isso é normal: <b>copie o endereço inteiro</b> dessa página e cole aqui.</p>
    <label>Endereço copiado</label><input id="codigo" placeholder="http://127.0.0.1:8888/callback?code=..." autocomplete="off">
    <button onclick="enviarCodigo()">Concluir</button>
  </div>
  <div class="msg" id="mSpot"></div>
  <details><summary>Avançado: já tenho um refresh token</summary>
    <label>Refresh token</label><input id="rtok" autocomplete="off">
    <button class="sec" onclick="salvarToken()">Salvar token</button>
    <label>Redirect URI (só mude se cadastrou outro no Spotify)</label><input id="redirIn">
  </details>
</div>

<div class="card">
  <h2>3. Ajustes</h2>
  <label>Tema das telas</label>
  <select id="tema">
    <option value="0">Escuro (vinil preto)</option>
    <option value="1">Claro (CD prateado)</option>
    <option value="2">Vintage (vitrola)</option>
    <option value="3">Divertido (vinil colorido)</option>
    <option value="4">High-tech (anéis neon)</option>
  </select>
  <p style="margin:4px 0 0;font-size:13px">Também dá para trocar no aparelho: página Sistema da tela redonda, girando a roda.</p>
  <label>Fuso horário</label>
  <select id="fuso">
    <option value="<-03>3">Brasília, São Paulo, Rio (UTC-3)</option>
    <option value="<-04>4">Manaus, Cuiabá (UTC-4)</option>
    <option value="<-05>5">Acre (UTC-5)</option>
    <option value="<-02>2">Fernando de Noronha (UTC-2)</option>
    <option value="WET0WEST,M3.5.0/1,M10.5.0">Lisboa</option>
    <option value="EST5EDT,M3.2.0,M11.1.0">Nova York</option>
  </select>
  <p style="margin-bottom:0"><b>Roda (motor de HD).</b> Gire o prato e veja a força aqui embaixo. Parado, ela deve ficar abaixo da sensibilidade; girando, acima.</p>
  <div class="info"><span>Força agora</span><span id="forca">-</span><span>Cliques</span><span id="cliques">-</span></div>
  <div class="medidor"><div id="barra"></div></div>
  <div class="linha"><div><label>Sensibilidade</label><input id="sens" type="number" min="5" max="400"></div>
  <div><label>Graus por clique</label><input id="graus" type="number" min="20" max="360"></div></div>
  <div class="linha"><div><label>Volume por clique (%)</label><input id="passo" type="number" min="1" max="10"></div>
  <div><label>Cliques para pular</label><input id="acao" type="number" min="1" max="20"></div></div>
  <label>Sentido do giro</label><select id="inv"><option value="0">Normal</option><option value="1">Invertido</option></select>
  <p style="margin-bottom:0"><b>Bateria.</b> Leitura agora: <span id="vbat">-</span>. Se não bater com o multímetro, digite a tensão medida:</p>
  <label>Tensão medida no multímetro (V)</label><input id="vmed" type="number" step="0.01" placeholder="ex.: 3.92">
  <button onclick="salvarAjustes()">Salvar ajustes</button>
  <div class="msg" id="mAj"></div>
</div>

<div class="card">
  <h2>Sistema</h2>
  <div class="info" id="info"></div>
  <button class="sec" onclick="acao('parear','Tela redonda: pareando por 60 s')">Parear a tela redonda</button>
  <details><summary>Atualizar o programa (arquivo .bin)</summary>
    <p>Na Arduino IDE: Sketch &gt; Exportar binário compilado. Escolha o arquivo vinylpod_principal.ino.bin.</p>
    <input type="file" id="bin" accept=".bin"><button class="sec" onclick="atualizar()">Enviar atualização</button>
  </details>
  <button class="sec" onclick="acao('reiniciar','Reiniciando...')">Reiniciar</button>
  <button class="perigo" onclick="if(confirm('Apagar Wi-Fi, Spotify e ajustes?'))acao('apagar','Apagado. Reiniciando...')">Apagar tudo (configuração de fábrica)</button>
  <div class="msg" id="mSis"></div>
</div>
</main>
<script>
const $=i=>document.getElementById(i);let est={},prim=true,redeSel='';
function msg(id,t,ok){const m=$(id);m.textContent=t;m.className='msg '+(ok===true?'k':ok===false?'e':'')}
async function post(url,dados){const f=new URLSearchParams(dados||{});const r=await fetch(url,{method:'POST',body:f});let j={};try{j=await r.json()}catch(e){}if(!r.ok&&!j.erro)j.erro='Erro '+r.status;return j}
function etq(id,ok,t1,t2){const e=$(id);e.textContent=ok?t1:t2;e.className='etq '+(ok?'ok':'pend')}
async function status(){try{const r=await fetch('/api/status');est=await r.json()}catch(e){return}
 const s=est;etq('eWifi',s.conectado,'conectado','falta');etq('eSpot',s.spotify.ok,'conectado',s.spotify.temToken?'erro':'falta');
 $('resumo').textContent=s.modo=='config'?'Modo de configuração. Siga os passos abaixo.':(s.musica.titulo?('Tocando: '+s.musica.titulo+' - '+s.musica.artista):'Pronto. Nada tocando agora.');
 $('avisoAp').className=s.conectado?'oculto':'';$('redir').textContent=s.spotify.redirect;
 $('forca').textContent=s.roda.forca.toFixed(0);$('cliques').textContent=s.roda.cliques;
 $('barra').style.width=Math.min(100,s.roda.forca/Math.max(1,s.ajustes.sens*3)*100)+'%';$('barra').style.background=s.roda.forca>s.ajustes.sens?'var(--v)':'var(--s)';
 $('vbat').textContent=s.bateria.volts.toFixed(2)+' V ('+s.bateria.pct+'%)';
 $('info').innerHTML='<span>Rede</span><span>'+(s.rede||'-')+(s.conectado?' ('+s.rssi+' dBm)':'')+'</span><span>Endereço</span><span>'+s.ip+' ou vinylpod.local</span><span>Tela redonda</span><span>'+(s.disco<0?'ainda não respondeu':s.disco<10?'conectada':'vista há '+s.disco+' s')+'</span><span>Spotify</span><span>'+(s.spotify.erro||(s.spotify.ok?'ok':'-'))+'</span><span>Versão</span><span>'+s.versao+'</span>';
 if(prim){prim=false;$('ssid').value=s.rede||'';$('cid').value=s.spotify.id||'';$('redirIn').value=s.spotify.redirect;
  const a=s.ajustes;$('fuso').value=a.fuso;if($('fuso').value!=a.fuso){const o=document.createElement('option');o.value=a.fuso;o.textContent=a.fuso;$('fuso').appendChild(o);$('fuso').value=a.fuso}
  $('tema').value=a.tema;$('sens').value=a.sens;$('graus').value=a.graus;$('passo').value=a.passo;$('acao').value=a.acao;$('inv').value=a.inv?1:0;
  if(s.modo=='config'&&!s.rede)procurar();}}
async function procurar(){$('redes').innerHTML='<p>Procurando...</p>';try{const r=await fetch('/api/redes');const l=await r.json();
 $('redes').innerHTML='';l.forEach(n=>{const d=document.createElement('div');d.className='rede';d.innerHTML='<span></span><span>'+(n.aberta?'':'&#128274; ')+(n.rssi>-60?'forte':n.rssi>-75?'média':'fraca')+'</span>';d.firstChild.textContent=n.ssid;
 d.onclick=()=>{document.querySelectorAll('.rede').forEach(x=>x.classList.remove('sel'));d.classList.add('sel');$('ssid').value=n.ssid;$('senha').focus()};$('redes').appendChild(d)});
 if(!l.length)$('redes').innerHTML='<p>Nenhuma rede encontrada.</p>'}catch(e){$('redes').innerHTML='<p>Falhou. Tente de novo.</p>'}}
async function salvarWifi(){if(!$('ssid').value){msg('mWifi','Escolha uma rede',false);return}
 const j=await post('/api/wifi',{ssid:$('ssid').value,senha:$('senha').value});
 if(j.ok)msg('mWifi','Salvo! O aparelho vai reiniciar e entrar na rede. Volte para o Wi-Fi da sua casa e abra http://vinylpod.local (ou o endereço que aparece na tela do aparelho).',true);else msg('mWifi',j.erro,false)}
async function salvarSpotify(){if(!$('cid').value){msg('mSpot','Cole o Client ID',false);return}
 const j=await post('/api/spotify',{id:$('cid').value.trim(),secret:$('csec').value.trim(),redirect:$('redirIn').value.trim()});
 if(!j.ok){msg('mSpot',j.erro,false);return}
 if(!est.conectado){msg('mSpot','Salvo. Conecte o Wi-Fi e volte aqui para entrar no Spotify.',true);return}
 $('passoCodigo').className='';msg('mSpot','Abrindo o Spotify...');window.open(j.url,'_blank')||(location.href=j.url)}
async function enviarCodigo(){let t=$('codigo').value.trim(),c=t;
 const m=t.match(/[?&]code=([^&#\s]+)/);if(m)c=decodeURIComponent(m[1]);
 if(/[?&]error=/.test(t)){msg('mSpot','O Spotify não autorizou. Tente de novo e toque em Concordo.',false);return}
 if(c.length<20){msg('mSpot','Cole o endereço inteiro da página que não carregou.',false);return}
 msg('mSpot','Conectando...');const j=await post('/api/codigo',{codigo:c});
 if(j.ok){msg('mSpot','Pronto! Spotify conectado. Toque uma música no celular.',true);$('passoCodigo').className='oculto';$('codigo').value=''}else msg('mSpot',j.erro,false)}
async function salvarToken(){const j=await post('/api/token',{refresh:$('rtok').value.trim()});msg('mSpot',j.ok?'Token salvo.':j.erro,!!j.ok)}
async function salvarAjustes(){const j=await post('/api/ajustes',{tema:$('tema').value,fuso:$('fuso').value,sens:$('sens').value,graus:$('graus').value,passo:$('passo').value,acao:$('acao').value,inv:$('inv').value,vmed:$('vmed').value});
 msg('mAj',j.ok?'Ajustes salvos.':j.erro,!!j.ok);$('vmed').value=''}
async function acao(a,t){const j=await post('/api/'+a);msg('mSis',j.ok?t:j.erro,!!j.ok)}
function copiar(id){const t=$(id).textContent;if(navigator.clipboard)navigator.clipboard.writeText(t);else{const i=document.createElement('textarea');i.value=t;document.body.appendChild(i);i.select();document.execCommand('copy');i.remove()}}
async function atualizar(){const f=$('bin').files[0];if(!f){msg('mSis','Escolha o arquivo .bin',false);return}
 msg('mSis','Enviando... não desligue o aparelho.');const d=new FormData();d.append('bin',f);
 try{const r=await fetch('/atualizar',{method:'POST',body:d});const t=await r.text();msg('mSis',r.ok?'Atualizado! Reiniciando...':t,r.ok)}catch(e){msg('mSis','Falhou o envio',false)}}
status();setInterval(status,800);
</script></body></html>)rawliteral";
