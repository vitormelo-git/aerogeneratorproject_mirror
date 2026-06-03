const mqtt = require('mqtt');
const mongoose = require('mongoose');
const Aerogerador = require('./src/models/aerogerador');

const URL_DO_SEU_BANCO = 'mongodb://127.0.0.1:27017/NOME_DO_SEU_BANCO'; 

mongoose.connect(URL_DO_SEU_BANCO)
    .then(() => console.log(" Conectado ao banco de dados com sucesso!"))
    .catch(err => console.error(" Erro ao conectar no banco:", err));

const clientId = 'backend_' + Math.random().toString(16).substr(2, 8);

const client = mqtt.connect('mqtt://igbt.eesc.usp.br:1883', { 
    clientId: clientId,
    username: 'iotsel',
    password: 'w800btplus'
});

client.on('connect', () => {
    console.log(" Conectado ao MQTT!");
    // Escuta qualquer placa que publicar neste padrão
    client.subscribe('aerogerador/+/telemetria');
});

client.on('message', async (topic, message) => {
    try {
        const idRecebido = topic.split('/')[1]; 
        const payload = JSON.parse(message.toString());
        
        const novaTelemetria = new Aerogerador({
            id_placa: idRecebido,
            torre: payload.torre,
            biruta: payload.biruta,
            relativo: payload.relativo,
            pa: payload.pa,
            potencia: payload.potencia,
            invertido: payload.invertido === 1
        });

        await novaTelemetria.save();
        console.log(` Dados do Aerogerador ${idRecebido} salvos no banco!`);

    } catch (erro) {
        console.error(" Erro ao salvar:", erro.message);
    }
});