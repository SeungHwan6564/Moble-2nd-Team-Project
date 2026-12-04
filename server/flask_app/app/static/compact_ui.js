/* Layout-only comparison build. All data still comes from the same read APIs. */
document.addEventListener('click',event=>{
  const open=event.target.closest('[data-open-dialog]');
  if(open){const dialog=document.getElementById(open.dataset.openDialog);if(dialog&&!dialog.open)dialog.showModal();}
  const close=event.target.closest('[data-close-dialog]');
  if(close)close.closest('dialog').close();
});
