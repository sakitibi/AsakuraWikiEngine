window.AskrCompiler = {
    /**
     * 複数ファイルのソース配列をWasmへ送り、C++側で結合・コンパイルしてバイトコードを取得する
     * @param {string[]} sourceTexts - 各ファイルのソースコードの配列
     * @returns {Uint8Array} バイトコードのバイナリ
     */
    compileArrayToBytecode: function(sourceTexts) {
        if (typeof Module === 'undefined' || !Module.HEAPU8) {
            throw new Error("Wasm module is not loaded yet.");
        }
        if (!sourceTexts || sourceTexts.length === 0) {
            throw new Error("Source texts array is empty.");
        }

        const encoder = new TextEncoder();
        const stringPtrs = [];
        let stringPtrsArrayPtr = 0;

        try {
            for (const text of sourceTexts) {
                const bytes = encoder.encode(text || "");
                const ptr = Module._malloc(bytes.length + 1);
                Module.HEAPU8.set(bytes, ptr);
                Module.HEAPU8[ptr + bytes.length] = 0;
                stringPtrs.push(ptr);
            }

            const ptrSize = 4;
            stringPtrsArrayPtr = Module._malloc(stringPtrs.length * ptrSize);
            
            const heap32 = new Uint32Array(Module.HEAPU8.buffer);
            const baseIndex = stringPtrsArrayPtr / ptrSize;
            for (let i = 0; i < stringPtrs.length; i++) {
                heap32[baseIndex + i] = stringPtrs[i];
            }

            const bufferPtr = Module._askr_compile_array(stringPtrsArrayPtr, stringPtrs.length);
            if (!bufferPtr) {
                throw new Error("Failed to compile: buffer pointer is null.");
            }

            const dataView = new DataView(Module.HEAPU8.buffer);
            const bytecodeSize = dataView.getUint32(bufferPtr, true);

            const bytecode = new Uint8Array(Module.HEAPU8.buffer, bufferPtr + 4, bytecodeSize).slice();

            Module._askr_free_buffer(bufferPtr);

            return bytecode;

        } finally {
            for (const ptr of stringPtrs) {
                Module._free(ptr);
            }
            if (stringPtrsArrayPtr) {
                Module._free(stringPtrsArrayPtr);
            }
        }
    }
};

document.addEventListener("DOMContentLoaded", function(){
    const compileBtn = document.getElementById('compile-btn');
    const statusDiv = document.getElementById('status');
    const fileInput = document.getElementById('file-input');
    const dropArea = document.getElementById('drop-area');
    const fileNameDisplay = document.getElementById('file-name');
    const outputInfo = document.getElementById('output-info');
    const downloadBtn = document.getElementById('download-btn');

    let loadedSourceTexts = [];
    let lastCompiledBytecode = null;
    let lastOutputFilename = "output.askb";

    dropArea.addEventListener('click', () => fileInput.click());

    fileInput.addEventListener('change', (e) => {
        if (e.target.files.length > 0) {
            handleFiles(e.target.files);
        }
    });

    dropArea.addEventListener('dragover', (e) => {
        e.preventDefault();
        dropArea.style.background = '#f0f7ff';
    });

    dropArea.addEventListener('dragleave', () => {
        dropArea.style.background = '#fff';
    });

    dropArea.addEventListener('drop', (e) => {
        e.preventDefault();
        dropArea.style.background = '#fff';
        if (e.dataTransfer.files.length > 0) {
            handleFiles(e.dataTransfer.files);
        }
    });

    async function handleFiles(files) {
        const fileArray = Array.from(files);
        lastOutputFilename = fileArray[0].name.replace(/\.[^/.]+$/, "") + "_merged.askb";
        fileNameDisplay.textContent = `選択中: ${fileArray.map(f => f.name).join(', ')} (${fileArray.length}ファイル)`;
        
        try {
            const readPromises = fileArray.map(file => {
                return new Promise((resolve, reject) => {
                    const reader = new FileReader();
                    reader.onload = (e) => resolve(e.target.result);
                    reader.onerror = (err) => reject(err);
                    reader.readAsText(file);
                });
            });

            loadedSourceTexts = await Promise.all(readPromises);
            statusDiv.textContent = `${fileArray.length}個のファイルを読み込みました`;
            compileBtn.disabled = false;

        } catch (err) {
            console.error(err);
            statusDiv.textContent = "ファイルの読み込みに失敗しました";
        }
    }

    compileBtn.addEventListener('click', () => {
        if (loadedSourceTexts.length === 0) {
            statusDiv.textContent = "ファイルが選択されていません。";
            return;
        }

        try {
            const startTime = performance.now();
            lastCompiledBytecode = AskrCompiler.compileArrayToBytecode(loadedSourceTexts);
            const endTime = performance.now();

            statusDiv.textContent = `コンパイル成功: ${(endTime - startTime).toFixed(2)} ms`;
            outputInfo.innerHTML = `<strong>コンパイル成功！</strong><br>サイズ: ${lastCompiledBytecode.byteLength} bytes`;
            downloadBtn.disabled = false;

        } catch (err) {
            console.error(err);
            statusDiv.textContent = "エラーが発生しました";
            outputInfo.textContent = "Error: " + err.message;
            lastCompiledBytecode = null;
            downloadBtn.disabled = true;
        }
    });

    downloadBtn.addEventListener('click', async () => {
        if (!lastCompiledBytecode) return;

        try {
            const options = {
                suggestedName: lastOutputFilename,
                types: [{
                    description: 'Askr Bytecode File',
                    accept: {
                        'application/octet-stream': ['.askb'],
                    },
                }],
            };

            const handle = await window.showSaveFilePicker(options);
            const writableStream = await handle.createWritable();
            await writableStream.write(lastCompiledBytecode);
            await writableStream.close();

            statusDiv.textContent = `ファイルを保存しました: ${handle.name}`;
        } catch (err) {
            if (err.name === 'AbortError') {
                statusDiv.textContent = "保存がキャンセルされました。";
                return;
            }
            console.error(err);
            statusDiv.textContent = "ファイルの保存に失敗しました: " + err.message;
        }
    });
});