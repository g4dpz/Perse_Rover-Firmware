#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include <esp_sleep.h>
#include <ServiceLocator.h>
#include <SingleExpanderLED.h>
#include <SinglePwmLED.h>
#include "Util/stdafx.h"
#include "Events.h"
#include "Pins.hpp"
#include "Periph/WiFiAP.h"
#include "Periph/I2C.h"
#include "Periph/SPIFFS.h"
#include "Devices/Input.h"
#include "Devices/AW9523.h"
#include "Devices/Motors.h"
#include "Devices/MotorDriveController.h"
#include "Devices/HeadlightsController.h"
#include "Devices/ArmController.h"
#include "Devices/CameraController.h"
#include "Devices/Battery.h"
#include "Devices/TCA9555.h"
#include "Services/TCPServer.h"
#include "Services/Comm.h"
#include "Services/Audio.h"
#include "States/PairState.h"
#include "Services/StateMachine.h"
#include <LEDService.h>
#include "Services/Feed.h"
#include "Services/Modules.h"
#include "States/DemoState.h"
#include "Services/BatteryLowService.h"
#include "JigHWTest/JigHWTest.h"
#include "Services/InactivityService.h"
#include "Util/HWVersion.h"
#include "Settings.h"

std::atomic<bool> g_shuttingDown{false};

[[noreturn]] void shutdown(){
	ESP_ERROR_CHECK(esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_AUTO));
	ESP_ERROR_CHECK(esp_sleep_pd_config(ESP_PD_DOMAIN_RC_FAST, ESP_PD_OPTION_AUTO));
	ESP_ERROR_CHECK(esp_sleep_pd_config(ESP_PD_DOMAIN_CPU, ESP_PD_OPTION_AUTO));
	ESP_ERROR_CHECK(esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL, ESP_PD_OPTION_AUTO));
	ESP_ERROR_CHECK(esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL));
	esp_deep_sleep_start();
}

void init(){
	Events::init(64, 32);

	if(JigHWTest::checkJig()){
		printf("Jig\n");
		auto test = new JigHWTest();
		test->start();
		vTaskDelete(nullptr);
	}

	if(!HWVersion::check()){
		while(true){
			vTaskDelay(1000);
			HWVersion::log();
		}
	}


	auto settings = new Settings();
	Services.set<Settings>(Service::Settings, settings);

	auto adc1 = new ADC(ADC_UNIT_1);

	auto i2c = new I2C(I2C_NUM_0, (gpio_num_t) I2C_SDA, (gpio_num_t) I2C_SCL);
	auto aw9523 = new AW9523(*i2c, 0x5b);

	auto battery = new Battery(*adc1);
	if(battery->isShutdown()){
		aw9523->resetDimOutputs();
		shutdown();
		return;
	}

	Services.set<Battery>(Service::Battery, battery);

	auto led = new LEDService();
	led->registerLED(LED::Camera, new SingleExpanderLED(*aw9523, EXP_LED_CAM, 0x05));
	led->registerLED(LED::Rear, new SingleExpanderLED(*aw9523, EXP_LED_REAR, 0xFF));
	led->registerLED(LED::MotorLeft, new SingleExpanderLED(*aw9523, EXP_LED_MOTOR_L, 0xFF));
	led->registerLED(LED::MotorRight, new SingleExpanderLED(*aw9523, EXP_LED_MOTOR_R, 0xFF));
	led->registerLED(LED::Arm, new SingleExpanderLED(*aw9523, EXP_LED_ARM, 0x0B));
	led->registerLED(LED::HeadlightLeft, new SingleExpanderLED(*aw9523, EXP_LED_FRONT_L, 0x10));
	led->registerLED(LED::HeadlightsRight, new SingleExpanderLED(*aw9523, EXP_LED_FRONT_R, 0x10));
	led->registerLED(LED::StatusGreen, new SingleExpanderLED(*aw9523, EXP_LED_STATUS_GREEN, 0x10));
	led->registerLED(LED::StatusYellow, new SingleExpanderLED(*aw9523, EXP_LED_STATUS_YELLOW, 0xFF));
	led->registerLED(LED::StatusRed, new SingleExpanderLED(*aw9523, EXP_LED_STATUS_RED, 0xFF));
	led->begin();
	Services.set<LEDService>(Service::LED, led);

	led->on(LED::Arm);

	gpio_install_isr_service(ESP_INTR_FLAG_LOWMED | ESP_INTR_FLAG_SHARED | ESP_INTR_FLAG_IRAM);

	auto ret = nvs_flash_init();
	if(ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND){
		ESP_ERROR_CHECK(nvs_flash_erase());
		ret = nvs_flash_init();
	}
	ESP_ERROR_CHECK(ret);

	auto spiffs = new SPIFFS();

	auto wifi = new WiFiAP();
	Services.set<WiFiAP>(Service::WiFi, wifi);
	auto tcp = new TCPServer();
	Services.set<TCPServer>(Service::TCP, tcp);

	auto feed = new Feed(*i2c);
	Services.set<Feed>(Service::Feed, feed);

	auto audio = new Audio(*aw9523);
	Services.set<Audio>(Service::Audio, audio);

	led->breathe(LED::Rear);

	auto input = new Input(*aw9523);
	Services.set<Input>(Service::Input, input);

	auto comm = new Comm();
	Services.set<Comm>(Service::Comm, comm);

	auto headlightsController = new HeadlightsController();
	Services.set<HeadlightsController>(Service::HeadLightsController, headlightsController);

	auto motorDriveController = new MotorDriveController();
	Services.set<MotorDriveController>(Service::MotorDriveController, motorDriveController);

	auto armController = new ArmController();
	Services.set<ArmController>(Service::ArmController, armController);

	auto cameraController = new CameraController();
	Services.set<CameraController>(Service::CameraController, cameraController);

	auto modules = new Modules(*i2c, *adc1);
	Services.set<Modules>(Service::Modules, modules);

	auto stateMachine = new StateMachine();
	Services.set<StateMachine>(Service::StateMachine, stateMachine);

	auto lowBatteryService = new BatteryLowService();
	Services.set<BatteryLowService>(Service::LowBattery, lowBatteryService);

	auto inactivityService = new InactivityService();

	audio->play("/spiffs/General/PowerOn.aac", true);

	stateMachine->transition<PairState>();
	stateMachine->begin();

	battery->setShutdownCallback([](){
		g_shuttingDown.store(true, std::memory_order_release);

		if(auto tcp = Services.get<TCPServer>(Service::TCP)){
			tcp->disconnect();
		}

		// Stop and delete StateMachine (destructor handles stop+wait)
		if(auto stateMachine = Services.get<StateMachine>(Service::StateMachine)){
			Services.set<StateMachine>(Service::StateMachine, nullptr);
			delete stateMachine;
		}

		if(auto motors = Services.get<MotorDriveController>(Service::MotorDriveController)){
			motors->setControl(Local);
			motors->setLocally({});
		}

		if(auto lowBatteryService = Services.get<BatteryLowService>(Service::LowBattery)){
			Services.set<BatteryLowService>(Service::LowBattery, nullptr);
			delete lowBatteryService;
		}

		if(auto led = Services.get<LEDService>(Service::LED)){
			for(int i = 0; i < (uint8_t) LED::COUNT; i++){
				led->off((LED) i);
			}
		}

		if(auto audio = Services.get<Audio>(Service::Audio)){
			Services.set<Audio>(Service::Audio, nullptr);
			audio->play("/spiffs/General/BattEmptyRover.aac", true);
			delayMillis(3000);
			delete audio;
		}

		shutdown();
	});

	battery->begin();
}

extern "C" void app_main(void){
	init();
	vTaskDelete(nullptr);
}
