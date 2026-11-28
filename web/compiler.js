window.AskrCompiler = {
    /**
     * ソース文字列をコンパイルし、バイトコードを生成する
     * @param {string} sourceText - ソースコード
     * @returns {Uint8Array} バイトコードのバイナリ配列
     */
    compileToBytecode: function(sourceText) {
        if (typeof Module === 'undefined' || !Module.HEAPU8) {
            throw new Error("Wasm module is not loaded yet.");
        }

        const encoder = new TextEncoder();
        const utf8Bytes = encoder.encode(sourceText);

        const sourcePtr = Module._malloc(utf8Bytes.length + 1);

        Module.HEAPU8.set(utf8Bytes, sourcePtr);
        Module.HEAPU8[sourcePtr + utf8Bytes.length] = 0;

        const outSizePtr = Module._malloc(8);

        try {
            const bufferPtr = Module._askr_compile(sourcePtr, outSizePtr);
            if (!bufferPtr) {
                throw new Error("Failed to compile: buffer pointer is null.");
            }

            const sizeOffset = outSizePtr >> 2;
            const bytecodeSize = Module.HEAPU32[sizeOffset];

            const bytecode = new Uint8Array(Module.HEAPU8.buffer, bufferPtr, bytecodeSize).slice();

            Module._askr_free_buffer(bufferPtr);

            return bytecode;
        } finally {
            Module._free(sourcePtr);
            Module._free(outSizePtr);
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

    let loadedSourceText = "";
    let lastCompiledBytecode = null;
    let lastOutputFilename = "output.askb";

    dropArea.addEventListener('click', () => fileInput.click());

    fileInput.addEventListener('change', (e) => {
        if (e.target.files.length > 0) {
            handleFile(e.target.files[0]);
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
            handleFile(e.dataTransfer.files[0]);
        }
    });

    function handleFile(file) {
        lastOutputFilename = file.name.replace(/\.[^/.]+$/, "") + ".askb";
        fileNameDisplay.textContent = `選択中: ${file.name} (${file.size} bytes)`;
        
        const reader = new FileReader();
        reader.onload = (e) => {
            loadedSourceText = e.target.result;
            statusDiv.textContent = `ファイルを読み込みました: ${file.name}`;
            compileBtn.disabled = false;
        };
        reader.readAsText(file);
    }

    // --- コンパイル実行処理 ---
    compileBtn.addEventListener('click', () => {
        if (!loadedSourceText) {
            statusDiv.textContent = "ファイルが選択されていません。";
            return;
        }

        try {
            const startTime = performance.now();

            lastCompiledBytecode = AskrCompiler.compileToBytecode(loadedSourceText);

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

    // --- ダウンロード処理 ---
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