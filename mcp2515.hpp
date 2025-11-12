/*
 * mcp2515.h
 *
 *  Created on: Nov 11, 2025
 *      Author: Oleksiy
 */

#pragma once

#include "../utils/queue.hpp"
#include "../interfaces/receive_transmitter.hpp"



namespace nikolex::mcp2515 {



enum COMMAND {
	RESET = 			0b11000000,
	READ = 				0b00000011,
	READ_RX_BUFFER =	0b10010000,
	WRITE = 			0b00000010,
	LOAD_TX_BUFFER = 	0b01000000,
	REQUEST_TO_SEND =	0b10000000,
	READ_STATUS = 		0b10100000,
	RX_STATUS = 		0b10110000,
	BIT_MODIFY = 		0b00000101,
	EMPTY_BYTE = 		0b01010101
};



class Device;

enum EVENT_TYPE {
	BASE_EVENT,
	READ_REGISTER_EVENT
};

struct Event {

};



struct ReadRegisterEvent: public Event {
	uint8_t registerAddress;
	uint8_t registerData;

	ReadRegisterEvent(uint8_t regAddress, uint8_t regData) :
		registerAddress(regAddress),
		registerData(regData){}
};

using baseEventCb_t = void(*)(Event* evt);
using readRegisterEventCb_t = void(*)(ReadRegisterEvent* evt);

struct QueueItem {
	uint8_t registerAddress;
	EVENT_TYPE evtType;
	void (*callback)(mcp2515::Device* ctx);
	void (* userCallback)(Event* evt);
	void* userData;
};

class Device {

	Queue<QueueItem, 10> queue;
	uint8_t buf[10];
	bool isBusy;
	ReceiveTransmitter& rt;


	void send(uint8_t* data, uint8_t dataSize){
		isBusy = true;
		rt.transmitReceive(buf, data, dataSize);
	}

	void handleReadRegister(){
			QueueItem* item = queue.getFirst();
			uint8_t readInstruction[3] = {READ, item->registerAddress, EMPTY_BYTE};
			send(readInstruction, 3);
	}

	void handleReset(){
		QueueItem* item = queue.getFirst();
		uint8_t resetInstruction[1] = {RESET};
		send(resetInstruction, 1);
	}


public:

	Device(ReceiveTransmitter& receiveTransmitter) : isBusy(false), rt(receiveTransmitter){
		rt.setDataReadyCb([](void* ctx){
			Device* self = (Device*)ctx;

			self->finish();
		}, this);

		reset();
	}


	void readRegister(uint8_t retisterAddress, readRegisterEventCb_t callback = nullptr, void* userData = nullptr){

		QueueItem* item = queue.createNext();
		if(!item) return;
		item->evtType = EVENT_TYPE::READ_REGISTER_EVENT;
		item->registerAddress = retisterAddress;
		item->userCallback = reinterpret_cast<baseEventCb_t>(callback);
		item->userData = userData;
		item->callback = [](Device* self){
			self->handleReadRegister();
		};
	}


	void reset(baseEventCb_t callback = nullptr, void* userData = nullptr){

		QueueItem* item = queue.createNext();
		if(!item) return;
		item->evtType = EVENT_TYPE::BASE_EVENT;
		item->userCallback = callback;
		item->userData = userData;
		item->callback = [](Device* self){
			self->handleReset();
		};
	}


	void handle(){
		if(isBusy) return;
		QueueItem* item = queue.getFirst();
		if(!item) return;
		if(item->callback){
			item->callback(this);
		}
	}

	void finish(){

			QueueItem* item = queue.getFirst();

			Event* pEvt;


			if(item->evtType == EVENT_TYPE::BASE_EVENT){
				Event evt;
				pEvt = &evt;
			}

			if(item->evtType == EVENT_TYPE::READ_REGISTER_EVENT){
				ReadRegisterEvent evt(item->registerAddress, buf[2]);
				pEvt = &evt;
			}

			if(item->userCallback){
				item->userCallback(pEvt);
			}

			queue.deleteFirst();
			isBusy = false;
	}

};



}


