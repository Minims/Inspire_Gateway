import {access, presets} from "zigbee-herdsman-converters/lib/exposes";
import {deviceEndpoints, light} from "zigbee-herdsman-converters/lib/modernExtend";

const names = ["cellier", "dressing"];
const endpoints = Object.fromEntries(names.map((name, i) => [name, i + 1]));
const buttons = Object.fromEntries(names.flatMap((name, i) =>
    ["defaut", "lune", "cycle", "centre"].map((button, j) => [`${name}_${button}`, [3 + i, 5 + j]])));

export default {
    zigbeeModel: ["GDANSK", "Inspire-Duo"],
    model: "GDANSK",
    vendor: "Inspire",
    description: "Passerelle Zigbee pour deux plafonniers Inspire",
    extend: [
        deviceEndpoints({endpoints}),
        light({
            endpointNames: names,
            colorTemp: {range: [153, 370], startup: false},
            powerOnBehavior: false,
            effect: false,
        }),
    ],
    exposes: Object.keys(buttons).map((name) => presets.enum(name, access.SET, ["press"])),
    toZigbee: [{
        key: Object.keys(buttons),
        convertSet: async (_entity, key, value, meta) => {
            if (value !== "press") throw new Error("Expected press");
            const [endpoint, code] = buttons[key];
            await meta.device.getEndpoint(endpoint).write("genAnalogOutput", {presentValue: code});
        },
    }],
};
