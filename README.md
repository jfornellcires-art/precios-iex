# Precios diarios de IEX

Arma apertura, máximo, mínimo, cierre y volumen de cada acción de EE. UU. a partir de los archivos históricos de la bolsa IEX.

**Data provided for free by IEX. By accessing or using IEX Historical Data, you agree to the [IEX Historical Data Terms of Use](https://www.iex.io/legal/hist-data-terms).**

- Son precios de operaciones hechas en IEX solamente, no en las demás bolsas. El volumen es una parte pequeña del total.
- Sirven como referencia. No son una base para decidir compras o ventas ni un consejo de inversión.
- Los precios salen como se negociaron ese día, sin ajustar por splits ni dividendos.

## Qué hay aquí

- `tops.c`: lee el archivo de IEX y saca los precios. No guarda el archivo, que pesa varios GB.
- `dia.py`: busca el archivo de un día y lo pasa por `tops`.
- `.github/workflows/un-dia.yml`: corre un día en GitHub. En **Actions**, abre **Armar un día de precios**, pulsa **Run workflow** y escribe la fecha.
- `pruebas/probar.py`: pruebas con datos inventados.
- `datos/`: un archivo comprimido por día, `symbol,open,high,low,close,volume,trades`.
