const mqtt = require('mqtt');
const express = require('express');
const app = express();
const http = require('http').createServer(app);
const io = require('socket.io')(http);

app.use(express.static(__dirname));

const mqttClient = mqtt.connect('mqtt://igbt.eesc.usp.br:1883', { 
    clientId: 'ponte_backend_' + Math.random().toString(16).substr(2, 8),
    username: 'iotsel',
    password: 'w800btplus'
});

// Memória local do servidor para evitar perda de dados estáticos (Race Conditions)
let estoqueLocaisServidor = {};

mqttClient.on('connect', () => {
    console.log("[MQTT] Conectado ao broker da USP com sucesso!");
    mqttClient.subscribe('aerogerador');
    mqttClient.subscribe('aerogerador/local'); // Inscrição no canal de localização estática
});

mqttClient.on('message', (topic, message) => {
    try {
        const payload = JSON.parse(message.toString());
        const idRecebido = String(payload.id); 

        if (topic === 'aerogerador') {
            io.emit('telemetria', { id: idRecebido, dados: payload });
        } 
        else if (topic === 'aerogerador/local') {
            // Salva no cache do servidor Node.js
            estoqueLocaisServidor[idRecebido] = payload.local;

            // Roteia em tempo real para quem já estiver com a página aberta
            io.emit('localizacao', { id: idRecebido, local: payload.local });
            console.log(`[REDE] Mapeamento atualizado: ID ${idRecebido} está em -> ${payload.local}`);
        }
    } catch (erro) {
        console.error("[ERRO] Falha ao processar mensagem MQTT:", erro.message);
    }
});

io.on('connection', (socket) => {
    console.log("[SOCKET] Um novo cliente conectou ao painel web.");

    // Sincronização imediata: Envia todos os locais armazenados para o novo cliente que acabou de abrir o HTML
    for (const id in estoqueLocaisServidor) {
        socket.emit('localizacao', { id: id, local: estoqueLocaisServidor[id] });
    }

    socket.on('enviar_comando', (comandoRecebido) => {
        try {
            let dados = JSON.parse(comandoRecebido.payload);
            dados.id = parseInt(comandoRecebido.id);
            mqttClient.publish('aerogerador/comandos', JSON.stringify(dados));
            console.log(`[PONTE] Comando enviado para o broker:`, dados);
        } catch (e) {
            console.error("[ERRO] Falha ao enviar comando:", e);
        }
    });
});

http.listen(3000, () => {
    console.log("Servidor Ponte iniciado com sucesso!");
    console.log("Visão da Frota:    http://localhost:3000/frota.html");
});