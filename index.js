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

mqttClient.on('connect', () => {
    console.log("🟢 [MQTT] Conectado ao broker da USP com sucesso!");
    mqttClient.subscribe('aerogerador');
    mqttClient.subscribe('aerogerador/local'); // Inscrição no novo canal estático
});

mqttClient.on('message', (topic, message) => {
    try {
        const payload = JSON.parse(message.toString());
        const idRecebido = String(payload.id); 

        if (topic === 'aerogerador') {
            io.emit('telemetria', { id: idRecebido, dados: payload });
        } 
        else if (topic === 'aerogerador/local') {
            // Roteia a localização estática de forma separada
            io.emit('localizacao', { id: idRecebido, local: payload.local });
            console.log(`📍 [REDE] Mapeamento: ID ${idRecebido} está em -> ${payload.local}`);
        }
    } catch (erro) {
        console.error("❌ Erro ao processar mensagem MQTT:", erro.message);
    }
});

io.on('connection', (socket) => {
    socket.on('enviar_comando', (comandoRecebido) => {
        try {
            let dados = JSON.parse(comandoRecebido.payload);
            dados.id = parseInt(comandoRecebido.id);
            mqttClient.publish('aerogerador/comandos', JSON.stringify(dados));
            console.log(`🚀 [PONTE] Comando enviado:`, dados);
        } catch (e) {
            console.error("❌ Erro ao enviar comando:", e);
        }
    });
});

http.listen(3000, () => {
    console.log("\n=========================================");
    console.log("🚀 Servidor Ponte iniciado com sucesso!");
    console.log("👉 Visão da Frota:    http://localhost:3000/frota.html");
    console.log("=========================================\n");
});