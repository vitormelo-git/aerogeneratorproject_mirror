const express = require('express');
const http = require('http');
const { Server } = require('socket.io');
const mqtt = require('mqtt');
const mongoose = require('mongoose');

// Importa o modelo do banco de dados (Ajuste o caminho se o seu arquivo estiver em outra pasta)
const Aerogerador = require('./aerogerador'); 

// ==========================================
// 1. CONFIGURAÇÃO DO SERVIDOR (Express + Socket.IO)
// ==========================================
const app = express();
const server = http.createServer(app);
const io = new Server(server);

// Middleware essencial para a API entender JSON
app.use(express.json());

// Serve os arquivos da pasta atual (onde deve estar o seu index.html)
app.use(express.static(__dirname));

// ==========================================
// 2. CONEXÃO COM O BANCO DE DADOS (MongoDB)
// ==========================================
mongoose.connect('mongodb://127.0.0.1:27017/banco_aerogerador', {
    useNewUrlParser: true,
    useUnifiedTopology: true
}).then(() => {
    console.log('[MONGODB] Conectado ao banco de dados com sucesso!');
}).catch((err) => {
    console.error('[MONGODB] Erro ao conectar:', err);
});

// ==========================================
// 3. CONEXÃO COM O BROKER LOCAL (Mosquitto)
// ==========================================
const clientMqtt = mqtt.connect('mqtt://127.0.0.1:1883'); // Mosquitto rodando no seu PC

clientMqtt.on('connect', () => {
    console.log('[MQTT] Conectado ao Mosquitto Local!');
    // O '+' é um curinga. Assim ele escuta qualquer aerogerador (1, 2, 3...)
    clientMqtt.subscribe('aerogerador/+/telemetria', (err) => {
        if (!err) console.log('[MQTT] Inscrito no tópico de telemetria.');
    });
});

// Recebendo dados da placa ESP32
clientMqtt.on('message', async (topic, message) => {
    try {
        const payload = JSON.parse(message.toString());
        const partesTopico = topic.split('/');
        const idPlaca = partesTopico[1]; // Extrai o ID da URL do tópico

        console.log(`[MQTT] Dados recebidos do Aerogerador ${idPlaca}:`, payload);

        // A. Salva no Banco de Dados
        const novoDado = new Aerogerador({
            id_placa: idPlaca,
            torre: payload.torre,
            biruta: payload.biruta,
            relativo: payload.relativo,
            pa: payload.pa,
            potencia: payload.potencia
        });
        await novoDado.save();

        // B. Envia para o HTML em tempo real (Socket.IO)
        io.emit('telemetria', { id: idPlaca, dados: payload });

    } catch (erro) {
        console.error('[MQTT] Erro ao processar mensagem:', erro);
    }
});

// ==========================================
// 4. WEBSOCKETS (Comunicação com o SEU index.html)
// ==========================================
io.on('connection', (socket) => {
    console.log('[SOCKET.IO] Nova aba do painel web conectada.');

    socket.on('enviar_comando', (dados) => {
        const topicoComando = `aerogerador/${dados.id}/comandos`;
        // Pega o que veio do HTML e joga pro Mosquitto
        clientMqtt.publish(topicoComando, dados.payload);
        console.log(`[SOCKET.IO] Comando repassado para ${topicoComando}:`, dados.payload);
    });
});

// ==========================================
// 5. API REST (Para o Programador do Site Principal)
// ==========================================

// ROTA GET: O site dele pede a telemetria mais recente
app.get('/api/aerogerador/:id_placa', async (req, res) => {
    try {
        const id = req.params.id_placa;
        const ultimoDado = await Aerogerador.findOne({ id_placa: id }).sort({ timestamp: -1 });

        if (!ultimoDado) {
            return res.status(404).json({ erro: "Nenhum dado encontrado para esta placa." });
        }
        res.status(200).json(ultimoDado);
    } catch (erro) {
        console.error("[API] Erro no GET:", erro);
        res.status(500).json({ erro: "Erro interno no servidor." });
    }
});

// ROTA POST: O site dele envia comandos para a máquina
app.post('/api/aerogerador/comando', (req, res) => {
    try {
        const comando = req.body; 
        
        if (!comando.id) {
            return res.status(400).json({ erro: "O campo 'id' é obrigatório no JSON." });
        }

        const topicoComando = `aerogerador/${comando.id}/comandos`;
        
        // Formata o pacote tirando o ID da raiz se necessário, ou manda o JSON inteiro
        const payloadMqtt = JSON.stringify(comando);

        clientMqtt.publish(topicoComando, payloadMqtt);
        console.log(`[API] Comando recebido e enviado via MQTT:`, payloadMqtt);
        
        res.status(200).json({ mensagem: "Comando processado e enviado para o hardware!" });
    } catch (erro) {
        console.error("[API] Erro no POST:", erro);
        res.status(500).json({ erro: "Erro ao enviar comando." });
    }
});

// ==========================================
// 6. INICIANDO O SERVIDOR
// ==========================================
const PORTA = 3000;
server.listen(PORTA, () => {
    console.log(`\n===========================================`);
    console.log(`🚀 SERVIDOR LIGADO!`);
    console.log(`▶️  Painel Web: http://localhost:${PORTA}`);
    console.log(`▶️  API REST:   http://localhost:${PORTA}/api/aerogerador/2`);
    console.log(`===========================================\n`);
});