import re,sys
W=r"\b(que|para|uma|pelo|pela|pelos|foi|foram|quando|também|ainda|deve|devem|isso|este|esta|estes|como|mais|sobre|entre|apenas|após|antes|depois|porque|sem|dos|das|nos|nas|ou|em|com|ao|aos|à|são|não|está|estão|ser|tem|têm|pode|podem|seu|sua|já|até|cada|mesmo|via|primeiro|seguinte|sim|então|aqui|onde|ele|ela|isto|essa|esse|nenhum|nenhuma|todos|todas|outro|outra|agora|ficou|fica|continua|continuam|usa|usar|usando|feito|executado|executada|leitura|escrita|teste|testes|registrador|registradores|nativo|nativa|porte|portado|portada|validação|evidência|limitações|próximo|pendente|resultado|arquivos|alterados|implementado|riscos)\b"
for f in sys.argv[1:]:
    for i,l in enumerate(open(f),1):
        s=re.sub(r"`[^`]*`|\([^)]*\.(md|c|h|py)[^)]*\)|https?://\S+","",l)
        hits=len(re.findall(W,s,re.I))+len(re.findall(r"[ãõçáéíóúâêô]",s))
        if hits>=2 or re.search(r"ção|ções|ã|õ",s): print(f"{f}:{i}")
